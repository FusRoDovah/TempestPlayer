#include "SpotifyApi.h"
#include "SpotifyAuth.h"
#include "SpotifyController.h"
#include "SpotifyEngine.h"

#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>
#include <QUrlQuery>

#include <functional>

using namespace tempest;

namespace {

class MemorySecrets : public ISecretStore {
public:
    QHash<QString, QString> values;
    SecretReadResult read(const QString &key) const override
    {
        return values.contains(key) ? SecretReadResult{SecretStatus::Ok, values.value(key)}
                                    : SecretReadResult{SecretStatus::NotFound, {}};
    }
    SecretStatus write(const QString &key, const QString &value) override
    {
        values.insert(key, value);
        return SecretStatus::Ok;
    }
    SecretStatus remove(const QString &key) override
    {
        values.remove(key);
        return SecretStatus::Ok;
    }
};

struct Request {
    QByteArray method;
    QString path; ///< With the query.
    QByteArray body;
    QByteArray authorization;
};

struct Response {
    int status = 200;
    QByteArray body;
    QByteArray headers;
};

/// Plays Spotify's accounts and API servers.
class FakeSpotify : public QObject {
public:
    QTcpServer server;
    QList<Request> requests;
    std::function<Response(const Request &)> answer;

    FakeSpotify()
    {
        connect(&server, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket *socket = server.nextPendingConnection()) {
                connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
                connect(socket, &QTcpSocket::readyRead, this, [this, socket] { serve(socket); });
            }
        });
        server.listen(QHostAddress::LocalHost);
    }
    QUrl url(const QString &path) const
    {
        return QUrl(QStringLiteral("http://127.0.0.1:%1/%2").arg(server.serverPort()).arg(path));
    }
    QList<Request> requestsTo(const QString &start) const
    {
        QList<Request> found;
        for (const Request &request : requests)
            if (request.path.startsWith(start))
                found.append(request);
        return found;
    }

private:
    void serve(QTcpSocket *socket)
    {
        QByteArray &buffer = m_buffers[socket];
        buffer += socket->readAll();
        const qsizetype end = buffer.indexOf("\r\n\r\n");
        if (end < 0)
            return;
        const QList<QByteArray> lines = buffer.first(end).split('\n');
        Request request;
        request.method = lines.value(0).split(' ').value(0);
        request.path = QString::fromLatin1(lines.value(0).split(' ').value(1));
        qsizetype length = 0;
        for (const QByteArray &line : lines) {
            const QByteArray lower = line.trimmed().toLower();
            if (lower.startsWith("content-length:"))
                length = lower.mid(15).trimmed().toLongLong();
            if (lower.startsWith("authorization:"))
                request.authorization = line.trimmed().mid(14).trimmed();
        }
        if (buffer.size() < end + 4 + length)
            return;
        request.body = buffer.mid(end + 4, length);
        m_buffers.remove(socket);
        requests.append(request);
        const Response response = answer ? answer(request) : Response{404, {}, {}};
        socket->write("HTTP/1.1 " + QByteArray::number(response.status) + " X\r\nContent-Type: application/json\r\n"
                      + response.headers + "Connection: close\r\nContent-Length: "
                      + QByteArray::number(response.body.size()) + "\r\n\r\n" + response.body);
        socket->disconnectFromHost();
    }
    QHash<QTcpSocket *, QByteArray> m_buffers;
};

QByteArray json(const QJsonObject &object)
{
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

QJsonObject track(const QString &id, const QString &name, qint64 durationMs = 200'000)
{
    return {{"type", "track"},
            {"id", id},
            {"uri", "spotify:track:" + id},
            {"name", name},
            {"duration_ms", durationMs},
            {"artists", QJsonArray{QJsonObject{{"name", "Artist A"}}, QJsonObject{{"name", "Artist B"}}}},
            {"album", QJsonObject{{"name", "Album"},
                                  {"images", QJsonArray{QJsonObject{{"url", "https://i.scdn.co/image/big"}, {"width", 640}},
                                                        QJsonObject{{"url", "https://i.scdn.co/image/mid"}, {"width", 300}}}}}},
            {"external_urls", QJsonObject{{"spotify", "https://open.spotify.com/track/" + id}}}};
}

} // namespace

class TestSpotify : public QObject {
    Q_OBJECT

    FakeSpotify m_fake;
    QNetworkAccessManager m_network;

    SpotifyAuth::Endpoints endpoints() const
    {
        return {.authorize = m_fake.url(QStringLiteral("authorize")), .token = m_fake.url(QStringLiteral("api/token"))};
    }

private slots:
    void init()
    {
        m_fake.requests.clear();
        m_fake.answer = {};
    }

    void signsInWithPkce()
    {
        MemorySecrets secrets;
        SpotifyAuth auth(secrets, m_network, endpoints());
        QSignalSpy browser(&auth, &SpotifyAuth::browserRequested);
        QSignalSpy session(&auth, &SpotifyAuth::sessionChanged);
        auth.setClientId(QStringLiteral(" client-1 "));
        QCOMPARE(secrets.values.value("spotify/clientId"), QStringLiteral("client-1"));
        m_fake.answer = [](const Request &) {
            return Response{200, json({{"access_token", "access-1"}, {"expires_in", 3600}, {"refresh_token", "refresh-1"}}), {}};
        };

        auth.signIn();
        QCOMPARE(browser.count(), 1);
        QVERIFY(auth.isSigningIn());
        const QUrlQuery query(browser.at(0).at(0).toUrl());
        QCOMPARE(query.queryItemValue("client_id"), QStringLiteral("client-1"));
        QCOMPARE(query.queryItemValue("code_challenge_method"), QStringLiteral("S256"));
        QCOMPARE(query.queryItemValue("redirect_uri", QUrl::FullyDecoded), QStringLiteral("http://127.0.0.1:43821/callback"));
        QVERIFY(query.queryItemValue("scope", QUrl::FullyDecoded).contains("user-modify-playback-state"));
        const QString state = query.queryItemValue("state");

        // A sign-in that TempestPlayer did not start is turned away.
        QNetworkReply *wrong = m_network.get(QNetworkRequest(QUrl("http://127.0.0.1:43821/callback?code=x&state=other")));
        QTRY_VERIFY(wrong->isFinished());
        QVERIFY(wrong->readAll().contains("not started by TempestPlayer"));
        wrong->deleteLater();
        QVERIFY(m_fake.requests.isEmpty());

        QNetworkReply *reply = m_network.get(QNetworkRequest(QUrl("http://127.0.0.1:43821/callback?code=the-code&state=" + state)));
        QTRY_VERIFY(reply->isFinished());
        QVERIFY(reply->readAll().contains("Signed in"));
        reply->deleteLater();
        QTRY_COMPARE(session.count(), 1);
        QVERIFY(auth.hasSession());
        QVERIFY(!auth.isSigningIn());
        QCOMPARE(secrets.values.value("spotify/refreshToken"), QStringLiteral("refresh-1"));

        // The secret that proves the sign-in matches the challenge sent before.
        const QUrlQuery form(QString::fromLatin1(m_fake.requests.at(0).body));
        QCOMPARE(form.queryItemValue("grant_type"), QStringLiteral("authorization_code"));
        QCOMPARE(form.queryItemValue("code"), QStringLiteral("the-code"));
        const QByteArray verifier = QUrl::fromPercentEncoding(form.queryItemValue("code_verifier").toLatin1()).toLatin1();
        QCOMPARE(QCryptographicHash::hash(verifier, QCryptographicHash::Sha256)
                     .toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals),
                 query.queryItemValue("code_challenge").toLatin1());

        QString token;
        auth.withToken([&token](const QString &value) { token = value; });
        QCOMPARE(token, QStringLiteral("access-1")); // Kept, not asked for again.
        QCOMPARE(m_fake.requests.size(), 1);

        auth.signOut();
        QVERIFY(!secrets.values.contains("spotify/refreshToken"));
    }

    void expiredSignInIsForgotten()
    {
        MemorySecrets secrets;
        secrets.values = {{"spotify/clientId", "client-1"}, {"spotify/refreshToken", "old"}};
        SpotifyAuth auth(secrets, m_network, endpoints());
        QSignalSpy problem(&auth, &SpotifyAuth::problem);
        m_fake.answer = [](const Request &) { return Response{400, json({{"error", "invalid_grant"}}), {}}; };
        bool called = false;
        QString token = QStringLiteral("unset");
        auth.withToken([&](const QString &value) { called = true; token = value; });
        QTRY_VERIFY(called);
        QVERIFY(token.isEmpty());
        QVERIFY(!auth.hasSession());
        QVERIFY(!secrets.values.contains("spotify/refreshToken"));
        QCOMPARE(problem.count(), 1);
        QVERIFY(problem.at(0).at(0).toString().contains("expired"));
    }

    void apiRenewsTokenAndWaits()
    {
        MemorySecrets secrets;
        secrets.values = {{"spotify/clientId", "client-1"}, {"spotify/refreshToken", "refresh-1"}};
        SpotifyAuth auth(secrets, m_network, endpoints());
        SpotifyApi api(auth, m_network, m_fake.url(QStringLiteral("v1/")));
        int tokens = 0;
        int calls = 0;
        m_fake.answer = [&](const Request &request) {
            if (request.path.startsWith("/api/token"))
                return Response{200, json({{"access_token", QStringLiteral("access-%1").arg(++tokens)}, {"expires_in", 3600}}), {}};
            ++calls;
            if (calls == 1)
                return Response{401, json({{"error", QJsonObject{{"status", 401}}}}), {}};
            if (calls == 2)
                return Response{429, {}, "Retry-After: 1\r\n"};
            return Response{200, json({{"display_name", "Dovah"}}), {}};
        };
        SpotifyApi::Answer answer;
        api.get(QStringLiteral("me"), [&](const SpotifyApi::Answer &result) { answer = result; });
        QTRY_VERIFY_WITH_TIMEOUT(answer.status != 0, 5000);
        QCOMPARE(answer.status, 200);
        QCOMPARE(answer.json.object().value("display_name").toString(), QStringLiteral("Dovah"));
        QCOMPARE(tokens, 2); // The refused token was replaced.
        QCOMPARE(m_fake.requestsTo("/v1/me").last().authorization, QByteArray("Bearer access-2"));

        // The token only goes to Spotify, also when a "next" link points elsewhere.
        bool done = false;
        api.get(QStringLiteral("https://example.com/v1/me"), [&](const SpotifyApi::Answer &result) {
            done = true;
            QCOMPARE(result.status, 0);
        });
        QVERIFY(done);
    }

    void readsSpotifyItems()
    {
        const std::optional<SpotifyItem> song = SpotifyController::trackFrom(track("t1", "Song"));
        QVERIFY(song);
        QCOMPARE(song->uri, QStringLiteral("spotify:track:t1"));
        QCOMPARE(song->subtitle, QStringLiteral("Artist A, Artist B"));
        QCOMPARE(song->artworkUrl, QStringLiteral("https://i.scdn.co/image/mid"));
        QCOMPARE(song->link, QStringLiteral("https://open.spotify.com/track/t1"));

        QJsonObject episode = track("e1", "Episode");
        episode["type"] = "episode";
        episode["uri"] = "spotify:episode:e1";
        QVERIFY(!SpotifyController::trackFrom(episode));
        QJsonObject local = track("l1", "Local");
        local["is_local"] = true;
        QVERIFY(!SpotifyController::trackFrom(local));

        // Spotify renamed a playlist's "tracks" to "items" in 2026; both work.
        const QJsonObject now{{"id", "p1"}, {"name", "Mix"}, {"owner", QJsonObject{{"display_name", "Dovah"}}},
                              {"items", QJsonObject{{"total", 12}}}};
        QCOMPARE(SpotifyController::itemFrom(SpotifyItem::Playlist, now)->subtitle, QStringLiteral("Dovah · 12 songs"));
        const QJsonObject before{{"id", "p2"}, {"name", "Old"}, {"tracks", QJsonObject{{"total", 1}}}};
        QCOMPARE(SpotifyController::itemFrom(SpotifyItem::Playlist, before)->subtitle, QStringLiteral("1 song"));
    }

    void listsAndPlaysLikedSongs()
    {
        MemorySecrets secrets;
        secrets.values = {{"spotify/clientId", "client-1"}, {"spotify/refreshToken", "refresh-1"}};
        SpotifyAuth auth(secrets, m_network, endpoints());
        SpotifyApi api(auth, m_network, m_fake.url(QStringLiteral("v1/")));
        SpotifyEngine engine(api);
        const QString second = m_fake.url(QStringLiteral("v1/me/tracks?offset=1")).toString();
        m_fake.answer = [&](const Request &request) {
            if (request.path.startsWith("/api/token"))
                return Response{200, json({{"access_token", "a"}, {"expires_in", 3600}}), {}};
            if (request.path.startsWith("/v1/me/tracks?offset=1"))
                return Response{200, json({{"items", QJsonArray{QJsonObject{{"track", track("t2", "Two")}}}}, {"next", QJsonValue()}}), {}};
            if (request.path.startsWith("/v1/me/tracks"))
                return Response{200, json({{"items", QJsonArray{QJsonObject{{"track", track("t1", "One")}}}}, {"next", second}}), {}};
            if (request.path == "/v1/me")
                return Response{200, json({{"display_name", "Dovah"}}), {}};
            if (request.path.startsWith("/v1/me/player/devices"))
                return Response{200, json({{"devices", QJsonArray{}}}), {}};
            return Response{404, {}, {}};
        };
        SpotifyController spotify(auth, api, engine);
        QTRY_COMPARE(spotify.items()->rowCount(), 2);
        QTRY_COMPARE(spotify.userName(), QStringLiteral("Dovah"));
        QVERIFY(!spotify.loading());

        QSignalSpy play(&spotify, &SpotifyController::playRequested);
        spotify.activate(1);
        QCOMPARE(play.count(), 1);
        const auto tracks = play.at(0).at(0).value<QList<TrackItem>>();
        QCOMPARE(tracks.size(), 2);
        QCOMPARE(tracks.at(1).path, QStringLiteral("spotify:track:t2"));
        QCOMPARE(tracks.at(1).artworkKey, QStringLiteral("https://i.scdn.co/image/mid"));
        QVERIFY(tracks.at(1).id.isEmpty()); // Not a library track.
        QCOMPARE(play.at(0).at(1).toInt(), 1);
    }

    void enginePlaysOnASpotifyApp()
    {
        MemorySecrets secrets;
        secrets.values = {{"spotify/clientId", "client-1"}, {"spotify/refreshToken", "refresh-1"}};
        SpotifyAuth auth(secrets, m_network, endpoints());
        SpotifyApi api(auth, m_network, m_fake.url(QStringLiteral("v1/")));
        SpotifyEngine engine(api);
        QJsonArray devices;
        bool premium = true;
        m_fake.answer = [&](const Request &request) {
            if (request.path.startsWith("/api/token"))
                return Response{200, json({{"access_token", "a"}, {"expires_in", 3600}}), {}};
            if (request.path.startsWith("/v1/me/player/devices"))
                return Response{200, json({{"devices", devices}}), {}};
            if (request.path.startsWith("/v1/me/player/play"))
                return premium ? Response{204, {}, {}}
                               : Response{403, json({{"error", QJsonObject{{"status", 403}, {"reason", "PREMIUM_REQUIRED"}}}}), {}};
            if (request.path == "/v1/me/player")
                return Response{200, json({{"is_playing", true}, {"progress_ms", 1500}, {"item", track("t1", "One", 180'000)},
                                           {"device", QJsonObject{{"volume_percent", 40}}}}), {}};
            return Response{204, {}, {}};
        };
        QSignalSpy errors(&engine, &IPlaybackEngine::errorOccurred);

        engine.load(QUrl("spotify:track:t1"));
        QTRY_COMPARE(errors.count(), 1);
        QVERIFY(errors.at(0).at(0).value<PlaybackError>().message.contains("No Spotify app is open"));
        QCOMPARE(engine.state(), PlaybackState::Failed);

        devices = {QJsonObject{{"id", "phone"}, {"type", "Smartphone"}, {"is_active", false}},
                   QJsonObject{{"id", "pc"}, {"type", "Computer"}, {"is_active", false}}};
        engine.load(QUrl("spotify:track:t1"), {.startMs = 2000});
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);
        const Request start = m_fake.requestsTo("/v1/me/player/play").last();
        QCOMPARE(start.method, QByteArray("PUT"));
        QVERIFY(start.path.contains("device_id=pc")); // A computer comes first.
        const QJsonObject body = QJsonDocument::fromJson(start.body).object();
        QCOMPARE(body.value("uris").toArray().first().toString(), QStringLiteral("spotify:track:t1"));
        QCOMPARE(body.value("position_ms").toInteger(), 2000);
        QTRY_COMPARE(engine.durationMs(), 180'000);
        QCOMPARE(engine.volume(), 0.4);

        engine.seek(60'000);
        QTRY_VERIFY(!m_fake.requestsTo("/v1/me/player/seek?position_ms=60000&device_id=pc").isEmpty());
        engine.pause();
        QCOMPARE(engine.state(), PlaybackState::Paused);
        QTRY_VERIFY(!m_fake.requestsTo("/v1/me/player/pause").isEmpty());

        premium = false;
        engine.load(QUrl("spotify:track:t1"));
        QTRY_COMPARE(errors.count(), 2);
        QVERIFY(errors.at(1).at(0).value<PlaybackError>().message.contains("Premium"));
    }
};

QTEST_GUILESS_MAIN(TestSpotify)
#include "tst_spotify.moc"
