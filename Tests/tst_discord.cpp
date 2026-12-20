#include "Controllers/PlaybackController.h"
#include "CoverArtArchive.h"
#include "DeezerCovers.h"
#include "Controllers/PresenceController.h"
#include "DiscordIpc.h"
#include "JsonSettingsStore.h"
#include "Support/FakePlaybackEngine.h"

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>
#include <QtEndian>

using namespace tempest;

/// Plays the part of the Discord app.
class FakeDiscord : public QObject {
    Q_OBJECT

public:
    explicit FakeDiscord(const QString &name)
    {
        connect(&server, &QLocalServer::newConnection, this, [this] {
            client = server.nextPendingConnection();
            connect(client, &QLocalSocket::readyRead, this, &FakeDiscord::read);
        });
        server.listen(name);
    }

    void send(quint32 opcode, const QJsonObject &message)
    {
        const QByteArray json = QJsonDocument(message).toJson(QJsonDocument::Compact);
        QByteArray frame(8, Qt::Uninitialized);
        qToLittleEndian<quint32>(opcode, frame.data());
        qToLittleEndian<quint32>(quint32(json.size()), frame.data() + 4);
        client->write(frame + json);
    }

    QLocalServer server;
    QLocalSocket *client = nullptr;
    QList<QPair<quint32, QJsonObject>> received;

private:
    void read()
    {
        buffer += client->readAll();
        while (buffer.size() >= 8) {
            const quint32 length = qFromLittleEndian<quint32>(buffer.constData() + 4);
            if (buffer.size() < 8 + qsizetype(length))
                return;
            received.append({qFromLittleEndian<quint32>(buffer.constData()),
                             QJsonDocument::fromJson(buffer.mid(8, length)).object()});
            buffer.remove(0, 8 + length);
        }
    }
    QByteArray buffer;
};

class RecordedPresence final : public IPresence {
public:
    void setActivity(const std::optional<PresenceActivity> &activity) override { shown.append(activity); }
    bool isConnected() const override { return true; }
    QList<std::optional<PresenceActivity>> shown;
};

class TestDiscord : public QObject {
    Q_OBJECT

private slots:
    void talksToDiscord()
    {
        // Pipe 0 is missing, as when another program took the name.
        const QString prefix = QStringLiteral("tempest-test-ipc-%1-").arg(QCoreApplication::applicationPid());
        auto discord = std::make_unique<FakeDiscord>(prefix + u'1');
        DiscordIpc ipc(QStringLiteral("123"), prefix);
        QSignalSpy connected(&ipc, &IPresence::connectedChanged);
        ipc.setActivity(PresenceActivity{.kind = PresenceActivity::Kind::Watching, .details = QStringLiteral("A"),
                                         .state = {}, .imageUrl = {}, .startMs = 1000, .endMs = 5000});
        ipc.setEnabled(true);
        QTRY_COMPARE(discord->received.size(), 1);
        QCOMPARE(discord->received.at(0).first, 0u);
        QCOMPARE(discord->received.at(0).second.value(u"client_id").toString(), QStringLiteral("123"));
        QVERIFY(!ipc.isConnected());

        discord->send(1, {{QStringLiteral("cmd"), QStringLiteral("DISPATCH")}, {QStringLiteral("evt"), QStringLiteral("READY")}});
        QTRY_VERIFY(ipc.isConnected());
        QTRY_COMPARE(discord->received.size(), 2); // The activity it kept.
        const QJsonObject activity = discord->received.at(1).second.value(u"args").toObject().value(u"activity").toObject();
        QCOMPARE(activity.value(u"type").toInt(), 3);
        QCOMPARE(activity.value(u"status_display_type").toInt(), 2);
        QCOMPARE(activity.value(u"details").toString(), QStringLiteral("A ")); // At least two characters.
        QCOMPARE(activity.value(u"timestamps").toObject().value(u"end").toInteger(), 5000);

        discord->send(3, {{QStringLiteral("n"), 7}});
        QTRY_COMPARE(discord->received.size(), 3);
        QCOMPARE(discord->received.at(2).first, 4u);
        QCOMPARE(discord->received.at(2).second.value(u"n").toInt(), 7);

        ipc.setActivity(std::nullopt);
        QTRY_COMPARE(discord->received.size(), 4);
        QVERIFY(!discord->received.at(3).second.value(u"args").toObject().contains(u"activity"));

        // Discord restarts.
        discord.reset();
        QTRY_VERIFY(!ipc.isConnected());
        QCOMPARE(connected.count(), 2);
        ipc.setEnabled(false);
    }

    void showsWhatPlays()
    {
        FakePlaybackEngine engine;
        JsonSettingsStore settings{QString()};
        PlaybackController player(engine, settings);
        RecordedPresence presence;
        qint64 now = 1'000'000;
        bool connected = false;
        PresenceController controller(player, presence, settings, [&](bool on) { connected = on; }, [&] { return now; });
        QVERIFY(!connected); // Off until the user wants it.
        const QUrl file = QUrl::fromLocalFile(QStringLiteral(TEMPEST_FIXTURES "/Music/sample.mp3"));
        player.open(file);
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);
        QVERIFY(!controller.activity());

        controller.setEnabled(true);
        QVERIFY(connected);
        QVERIFY(settings.value(QStringLiteral("discord.enabled")).toBool());
        QCOMPARE(presence.shown.size(), 1); // At once.
        PresenceActivity shown = *presence.shown.constLast();
        QCOMPARE(shown.kind, PresenceActivity::Kind::Listening);
        QCOMPARE(shown.details, QStringLiteral("sample"));
        QCOMPARE(shown.startMs, now);
        QCOMPARE(shown.endMs, now + FakePlaybackEngine::kDurationMs);
        QVERIFY(shown.imageUrl.isEmpty()); // Local covers stay here.

        // Playing on changes nothing; a jump does, but not too often.
        now += 1000;
        engine.advance(1000);
        QCOMPARE(presence.shown.size(), 1);
        player.seek(8000);
        QCOMPARE(presence.shown.size(), 1);
        QTRY_COMPARE(presence.shown.size(), 2);
        QCOMPARE(presence.shown.constLast()->startMs, now - 8000);

        QVERIFY(presence.shown.constLast()->asGame); // Also shown in voice channels.
        controller.setAsGame(false);
        QTRY_VERIFY_WITH_TIMEOUT(!presence.shown.constLast()->asGame, 10000);
        controller.setAsGame(true);
        QTRY_VERIFY_WITH_TIMEOUT(presence.shown.constLast()->asGame, 10000);
        presence.shown.remove(2, presence.shown.size() - 2);
        controller.setHideTitles(true);
        QTRY_COMPARE(presence.shown.size(), 3);
        QCOMPARE(presence.shown.constLast()->details, QStringLiteral("Listening to music"));
        player.togglePlay();
        QTRY_COMPARE(presence.shown.size(), 4);
        QCOMPARE(presence.shown.constLast()->state, QStringLiteral("Paused"));
        QCOMPARE(presence.shown.constLast()->startMs, 0);
        controller.setHideTitles(false);

        // A YouTube video shows its public thumbnail. The fake engine fails it,
        // which clears the activity.
        player.open(QUrl(QStringLiteral("https://youtu.be/aqz-KE-bpKQ")));
        engine.setHasVideo(true);
        const std::optional<PresenceActivity> video = controller.activity();
        QVERIFY(video);
        QCOMPARE(video->kind, PresenceActivity::Kind::Watching);
        QCOMPARE(video->imageUrl, QStringLiteral("https://i.ytimg.com/vi/aqz-KE-bpKQ/hqdefault.jpg"));
        QTRY_VERIFY(!presence.shown.constLast().has_value());

        controller.setEnabled(false);
        QVERIFY(!connected);
    }

    void picksTheRightSongAtDeezer()
    {
        const auto match = [](const char *artist, const char *title, const char *album, const char *picture) {
            return DeezerCovers::Match{QString::fromUtf8(artist), QString::fromUtf8(title), QString::fromUtf8(album),
                                       QString::fromLatin1(picture)};
        };
        const ICoverFinder::Song song{.artist = QStringLiteral("Seeed, Guest"), .album = QStringLiteral("The Album!"),
                                      .title = QStringLiteral("Augen-Bling")};
        QCOMPARE(DeezerCovers::pictureFor(song, {
            match("Someone", "Augenbling", "The Album", "https://x/cover-band"),
            match("SEEED", "Another", "The Album", "https://x/other-song"),
            match("Seeed", "Augenbling (feat. Guest)", "Best Of", "https://x/best-of"),
            match("Seeed", "Augenbling", "The Album", "https://x/album"),
        }), QStringLiteral("https://x/album"));
        QCOMPARE(DeezerCovers::pictureFor(song, {match("Seeed", "Augenbling", "Best Of", "https://x/best-of")}),
                 QStringLiteral("https://x/best-of"));
        QCOMPARE(DeezerCovers::pictureFor(song, {match("Seeed", "Augenbling", "The Album", "http://x/unsafe"),
                                                 match("", "", "", "https://x/nothing")}), QString());
        const ICoverFinder::Song japanese{.artist = QString::fromUtf8("ヨルシカ"), .album = {}, .title = QString::fromUtf8("春泥棒")};
        QCOMPARE(DeezerCovers::pictureFor(japanese, {match("ヨルシカ", "だから僕は", "", "https://x/no"),
                                                     match("ヨルシカ", "春泥棒", "", "https://x/yes")}),
                 QStringLiteral("https://x/yes"));
    }

    void asksDeezerFirst()
    {
        struct Next : ICoverFinder {
            int asked = 0;
            void find(const Song &, Done done) override { ++asked; done(QStringLiteral("https://next")); }
        } next;
        QTcpServer server;
        QByteArray body = R"({"data":[{"title":"Song","artist":{"name":"A"},"album":{"title":"X","cover_big":"https://x/a"}}]})";
        QString query;
        connect(&server, &QTcpServer::newConnection, this, [&] {
            QTcpSocket *socket = server.nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, socket, [&, socket] {
                query = QUrl::fromPercentEncoding(socket->readAll().split(' ').value(1));
                socket->write("HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Length: " + QByteArray::number(body.size())
                              + "\r\n\r\n" + body);
                socket->disconnectFromHost();
            });
        });
        QVERIFY(server.listen(QHostAddress::LocalHost));
        DeezerCovers covers(next, QUrl(QStringLiteral("http://127.0.0.1:%1/search").arg(server.serverPort())));
        QString found;
        const auto find = [&] {
            found.clear();
            covers.find({.artist = QStringLiteral("A, B"), .album = {}, .title = QStringLiteral("Song")},
                        [&](const std::optional<QString> &address) { found = address.value_or(QStringLiteral("failed")); });
        };
        find();
        QTRY_COMPARE(found, QStringLiteral("https://x/a"));
        QVERIFY2(query.endsWith(u"q=A Song"), qPrintable(query));
        QCOMPARE(next.asked, 0);
        body = R"({"data":[]})";
        find();
        QTRY_COMPARE(found, QStringLiteral("https://next"));
        server.close(); // Not reachable.
        find();
        QTRY_COMPARE(found, QStringLiteral("https://next"));
        QCOMPARE(next.asked, 2);
    }

    void findsCoversOnline()
    {
        QTcpServer server;
        QStringList asked;
        bool broken = false;
        connect(&server, &QTcpServer::newConnection, this, [&] {
            QTcpSocket *socket = server.nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, socket, [&, socket] {
                const QString path = QUrl::fromPercentEncoding(socket->readAll().split(' ').value(1));
                asked.append(path);
                QByteArray status = "404 Not Found";
                QByteArray body;
                if (broken) {
                    status = "503 Busy";
                } else if (path.contains(u"release:\"Album\" AND artist:\"A\"")) {
                    status = "200 OK";
                    body = R"({"releases":[{"release-group":{"id":"bare"}},{"release-group":{"id":"good"}}]})";
                } else if (path.startsWith(u"/search")) {
                    status = "200 OK";
                    body = R"({"releases":[]})";
                } else if (path.contains(u"/good/")) {
                    status = "307 Temporary Redirect\r\nLocation: http://elsewhere.invalid/";
                }
                socket->write("HTTP/1.1 " + status + "\r\nConnection: close\r\nContent-Length: "
                              + QByteArray::number(body.size()) + "\r\n\r\n" + body);
                socket->disconnectFromHost();
            });
        });
        QVERIFY(server.listen(QHostAddress::LocalHost));
        const QString base = QStringLiteral("http://127.0.0.1:%1/").arg(server.serverPort());
        CoverArtArchive covers({.search = QUrl(base + QStringLiteral("search")), .pictures = base}, 0);

        FakePlaybackEngine engine;
        JsonSettingsStore settings{QString()};
        PlaybackController player(engine, settings);
        RecordedPresence presence;
        PresenceController controller(player, presence, settings, [](bool) {}, {}, &covers);
        const auto play = [&](const QString &artist, const QString &album) {
            player.playTracks({{.id = QStringLiteral("1"), .title = QStringLiteral("Song"), .artist = artist, .album = album,
                                .path = QStringLiteral(TEMPEST_FIXTURES "/Music/sample.mp3"), .codec = {}, .artworkKey = {}}}, 0);
        };
        play(QStringLiteral("A, B"), QStringLiteral("Album"));
        QTest::qWait(50);
        QVERIFY(asked.isEmpty()); // Nothing is sent while Discord is off.

        controller.setEnabled(true);
        // Found under the first artist; the first album has no picture.
        QTRY_COMPARE(controller.activity()->imageUrl, base + QStringLiteral("release-group/good/front-250"));
        const qsizetype requests = asked.size();
        player.togglePlay();
        player.togglePlay();
        QTest::qWait(50);
        QCOMPARE(asked.size(), requests); // Remembered.
        controller.setHideTitles(true);
        QVERIFY(controller.activity()->imageUrl.isEmpty());
        play(QStringLiteral("Other"), QStringLiteral("Secret"));
        QTest::qWait(50);
        QCOMPARE(asked.size(), requests);

        // A failed search is repeated; an empty one is not.
        broken = true;
        controller.setHideTitles(false);
        QTRY_COMPARE(asked.size(), requests + 5); // Busy: four more attempts.
        QTest::qWait(50);
        broken = false;
        player.togglePlay();
        QTRY_COMPARE(asked.size(), requests + 7); // By album, then by title.
        QTest::qWait(50);
        player.togglePlay();
        QTest::qWait(50);
        QCOMPARE(asked.size(), requests + 7);
        QVERIFY(controller.activity()->imageUrl.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestDiscord)
#include "tst_discord.moc"
