#include "AniListAccount.h"
#include "AniListClient.h"
#include "Controllers/AnimeController.h"
#include "Controllers/AnimeSyncController.h"
#include "Controllers/VideoController.h"
#include "JsonSettingsStore.h"
#include "Controllers/PlaybackController.h"
#include "Controllers/PresenceController.h"
#include "Services/EpisodePresence.h"
#include "Services/StoreRunner.h"
#include "Services/StreamedEpisodeKeeper.h"
#include "SqliteStore.h"
#include "Support/FakePlaybackEngine.h"
#include "Support/WaitForWrites.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <QUrlQuery>

using namespace tempest;
using Remote = IAnimeAccount::Status;

namespace {

AnimeEntry entry(int id, const QString &name, int episodes)
{
    AnimeEntry result;
    result.id = id;
    result.title = name;
    result.names = {name};
    result.episodes = episodes;
    result.format = AnimeEntry::Format::Series;
    result.english = name + QStringLiteral(" in English");
    result.coverAddress = QStringLiteral("https:") + QStringLiteral("//a.example/%1.jpg").arg(id);
    return result;
}

class FakeFinder final : public IAnimeFinder {
public:
    void find(const Query &query, Done done) override
    {
        done(query.title.startsWith(u"Show") ? QList{entry(1, QStringLiteral("Show"), 3), entry(2, QStringLiteral("Show Season 2"), 2),
                                            entry(3, QStringLiteral("Show Season 2 Part 2"), 2)}
                                    : QList<AnimeEntry>());
    }
    void cancel() override {}
    void loadCover(const AnimeEntry &, CoverDone done) override { done({}); }
};

class FakePresence final : public IPresence {
public:
    void setActivity(const std::optional<PresenceActivity> &) override {}
    bool isConnected() const override { return true; }
};

class FakeAccount final : public IAnimeAccount {
public:
    bool needsClientId() const override { return false; }
    QString clientId() const override { return QStringLiteral("1"); }
    void setClientId(const QString &) override {}
    bool isSignedIn() const override { return signedIn; }
    bool isSigningIn() const override { return false; }
    void signIn() override
    {
        signedIn = true;
        emit sessionChanged();
    }
    void cancelSignIn() override {}
    void signOut() override
    {
        signedIn = false;
        emit sessionChanged();
    }
    void loadList(ListDone done) override
    {
        ++loads;
        done(broken ? std::nullopt : std::optional(list));
    }
    void save(int id, const Change &change, SaveDone done) override
    {
        if (broken)
            return done(std::nullopt);
        Entry &entry = list.entries[id];
        entry.status = change.status.value_or(entry.status);
        entry.progress = change.progress.value_or(entry.progress);
        saved.append(QStringLiteral("%1:%2:%3").arg(id).arg(int(entry.status)).arg(entry.progress));
        done(entry);
    }

    bool signedIn = false;
    bool broken = false;
    int loads = 0;
    List list{QStringLiteral("Rimuru"), {}};
    QStringList saved;
};

class MemorySecrets final : public ISecretStore {
public:
    SecretReadResult read(const QString &key) const override
    {
        return {values.contains(key) ? SecretStatus::Ok : SecretStatus::NotFound, values.value(key)};
    }
    SecretStatus write(const QString &key, const QString &value) override
    {
        values.insert(key, value);
        return SecretStatus::Ok;
    }
    SecretStatus remove(const QString &key) override { return values.remove(key) ? SecretStatus::Ok : SecretStatus::NotFound; }

    QHash<QString, QString> values;
};

} // namespace

class TestAnimeSync : public QObject {
    Q_OBJECT
private slots:
    void syncsBothWays()
    {
        QTemporaryDir dir;
        StoreRunner runner([path = dir.filePath(QStringLiteral("library.db"))] { return std::make_unique<SqliteStore>(path); });
        runner.write([](IStore &store) {
            for (const auto *name : {"Show S01E01", "Show S01E02", "Show S01E03", "Show S02E01", "Show S02E02", "Show S02E03", "Show S02E04", "Other S01E01"}) {
                const QString path = QStringLiteral("C:/v/%1.mkv").arg(QLatin1String(name));
                store.library().saveVideo({path, 1, 1}, name, QLatin1String(name), {.durationMs = 1000, .width = 0, .height = 0, .codec = {}, .picture = {}}, {}, {});
            }
            store.user().saveVideoPosition(QStringLiteral("C:/v/Other S01E01.mkv"), 0, true);
        });
        JsonSettingsStore settings{QString()};
        waitForWrites(runner);
        VideoController videos(runner);
        FakeFinder finder;
        AnimeController anime(videos, settings, finder);
        FakeAccount account;
        std::optional<AnimeSyncController> sync(std::in_place, anime, videos, settings, account);
        const auto id = [&](const QString &title) {
            for (const SeriesItem &series : videos.allSeries()) {
                for (const VideoItem &video : series.episodes) {
                    if (video.title == title)
                        return video.id;
                }
            }
            return QString();
        };
        const auto watched = [&] {
            QStringList result;
            for (const SeriesItem &series : videos.allSeries()) {
                for (const VideoItem &video : series.episodes) {
                    if (video.watched && video.name.title == u"Show")
                        result.append(QStringLiteral("%1.%2").arg(video.name.season).arg(video.name.episode));
                }
            }
            return result.join(u' ');
        };
        const auto settle = [] { QTest::qWait(700); };
        QTRY_COMPARE(videos.seriesTotal(), 2);
        videos.setWatched(id(QStringLiteral("Show S1 E1")), true);
        settle();
        QCOMPARE(account.loads, 0); // Not signed in.

        // Connecting: what was watched here goes there, and the other way.
        account.list.entries.insert(2, {Remote::Watching, 1});
        sync->signIn();
        QVERIFY(anime.isOnline());
        QTRY_COMPARE(account.saved, QStringList{QStringLiteral("1:0:1")});
        QTRY_COMPARE(watched(), QStringLiteral("1.1 2.1"));
        settle();
        QCOMPARE(account.saved.size(), 1);
        QCOMPARE(account.loads, 1);
        QCOMPARE(sync->userName(), QStringLiteral("Rimuru"));

        // The last episode completes it; the second part starts at its own 1.
        videos.setWatched(id(QStringLiteral("Show S1 E3")), true);
        QTRY_COMPARE(account.saved.value(1), QStringLiteral("1:4:3"));
        videos.setWatched(id(QStringLiteral("Show S2 E2")), true);
        QTRY_COMPARE(account.saved.value(2), QStringLiteral("2:4:2"));
        videos.setWatched(id(QStringLiteral("Show S2 E3")), true);
        QTRY_COMPARE(account.saved.value(3), QStringLiteral("3:0:1"));
        videos.openSeries(QStringLiteral("show"));
        videos.opened()->setSeason(2);
        QVERIFY(sync->canTrack());
        QCOMPARE(sync->progress(), 3);
        QCOMPARE(sync->episodes(), 4);
        QCOMPARE(sync->status(), AnimeSyncController::Watching);

        // Nothing is taken back, here or there.
        videos.setWatched(id(QStringLiteral("Show S1 E3")), false);
        settle();
        QCOMPARE(account.saved.size(), 4);
        QCOMPARE(watched(), QStringLiteral("1.1 2.1 2.2 2.3"));
        account.list.entries[3].progress = 0;
        sync->syncNow();
        settle();
        QCOMPARE(account.saved.size(), 4);
        QCOMPARE(watched(), QStringLiteral("1.1 2.1 2.2 2.3"));

        // The user's own choice. A finished season has every episode watched.
        sync->setStatus(AnimeSyncController::Paused);
        QCOMPARE(account.saved.constLast(), QStringLiteral("3:2:0"));
        sync->setStatus(AnimeSyncController::Completed);
        QCOMPARE(account.saved.constLast(), QStringLiteral("3:4:2"));
        QTRY_COMPARE(watched(), QStringLiteral("1.1 2.1 2.2 2.3 2.4"));
        settle();
        QCOMPARE(account.saved.size(), 6);

        // An anime that is not in the library.
        QCOMPARE(sync->statusOf(9), AnimeSyncController::NotListed);
        sync->setStatusOf(9, AnimeSyncController::Planned, 24);
        QCOMPARE(sync->statusOf(9), AnimeSyncController::Planned);
        QCOMPARE(sync->progressOf(9), 0);
        sync->setStatusOf(9, AnimeSyncController::Completed, 24);
        QCOMPARE(sync->progressOf(9), 24);
        QCOMPARE(account.saved.mid(6), (QStringList{QStringLiteral("9:1:0"), QStringLiteral("9:4:24")}));
        settle();
        account.saved.resize(6);

        // What was watched without a connection follows after it is back.
        account.list.entries.remove(1);
        account.broken = true;
        sync->syncNow();
        videos.setWatched(id(QStringLiteral("Show S1 E1")), false);
        settle();
        videos.setWatched(id(QStringLiteral("Show S1 E2")), true);
        settle();
        QCOMPARE(account.saved.size(), 6);
        sync.reset();
        account.broken = false;
        sync.emplace(anime, videos, settings, account);
        QTRY_COMPARE(account.saved.value(6), QStringLiteral("1:0:2"));

        sync->signOut();
        QVERIFY(!sync->canTrack());
        QVERIFY(!sync->hasList());
        sync->setStatusOf(9, AnimeSyncController::Watching, 24); // Does nothing.
        videos.setWatched(id(QStringLiteral("Show S1 E3")), true);
        settle();
        QCOMPARE(account.saved.size(), 7);
    }

    void countsStreamedEpisodes()
    {
        StoreRunner runner([] { return std::make_unique<SqliteStore>(QStringLiteral(":memory:")); });
        JsonSettingsStore settings{QString()};
        VideoController videos(runner);
        FakeFinder finder;
        AnimeController anime(videos, settings, finder);
        FakeAccount account;
        AnimeSyncController sync(anime, videos, settings, account);
        QSignalSpy notices(&sync, &AnimeSyncController::notice);
        const auto add = [&](const char *series, int season, int number, int last) {
            sync.addStreamed({QLatin1String(series), season, number, last});
            QTest::qWait(700);
            return account.saved.join(u' ');
        };
        QCOMPARE(add("Show", 0, 1, 3), QString()); // Not signed in.
        account.list.entries.insert(1, {Remote::Planned, 0});
        sync.signIn();
        QCOMPARE(add("Show (Dub)", 0, 2, 3), QStringLiteral("1:0:2"));
        QCOMPARE(notices.size(), 1);
        QCOMPARE(add("Show", 0, 1, 3), QStringLiteral("1:0:2")); // Watched again.
        QCOMPARE(add("Show", 0, 3, 3), QStringLiteral("1:0:2 1:4:3")); // The last.
        account.saved.clear();
        // Seasons by label and by title, and the second part of one.
        QCOMPARE(add("Show", 2, 1, 4), QStringLiteral("2:0:1"));
        QCOMPARE(add("Show Season 2", 2, 3, 4), QStringLiteral("2:0:1 3:0:1"));
        account.saved.clear();

        // Unclear ones are left alone, and the user can help.
        notices.clear();
        QCOMPARE(add("Show", 0, 9, 9), QString());
        QCOMPARE(add("Show", 0, 0, 3), QString());
        QCOMPARE(add("Odd Name", 0, 4, 12), QString());
        QCOMPARE(notices.size(), 3);
        // What surely is no anime is not asked about, also with the name of one.
        sync.addStreamed({.series = QStringLiteral("Show"), .number = 3, .last = 3, .mayBeAnime = false});
        QTest::qWait(700);
        QVERIFY(account.saved.isEmpty());
        QCOMPARE(notices.size(), 3);
        anime.rememberStreamed(QStringLiteral("Odd Name (Dub)"), 8, 12);
        QCOMPARE(add("Odd Name", 0, 4, 12), QStringLiteral("8:0:4"));
        account.broken = true;
        add("Odd Name", 0, 5, 12);
        account.broken = false;
        sync.syncNow(); // Not lost.
        QTRY_COMPARE(account.saved.constLast(), QStringLiteral("8:0:5"));
    }

    void showsEpisodesOnDiscord()
    {
        QTemporaryDir dir;
        const auto pathOf = [&](const char *name) { return dir.filePath(QLatin1String(name)); };
        StoreRunner runner([path = dir.filePath(QStringLiteral("library.db"))] { return std::make_unique<SqliteStore>(path); });
        for (const char *name : {"Show S02E03.mkv", "Other S01E01.mkv", "web.mkv"}) {
            QFile file(pathOf(name));
            QVERIFY(file.open(QIODevice::WriteOnly));
            if (qstrcmp(name, "web.mkv") != 0)
                runner.write([path = pathOf(name), name](IStore &store) { store.library().saveVideo({path, 1, 1}, name, QLatin1String(name), {.durationMs = 1000, .width = 0, .height = 0, .codec = {}, .picture = {}}, {}, {}); });
        }
        JsonSettingsStore settings{QString()};
        settings.setValue(QStringLiteral("discord.enabled"), true);
        waitForWrites(runner);
        VideoController videos(runner);
        FakeFinder finder;
        AnimeController anime(videos, settings, finder);
        FakePlaybackEngine engine;
        PlaybackController player(engine, settings);
        FakePresence discord;
        PresenceController presence(player, discord, settings, [](bool) {});
        EpisodePresence episodes(player, videos, anime, presence);
        QTRY_COMPARE(videos.seriesTotal(), 2);
        const auto shown = [&] {
            const PresenceActivity activity = presence.activity().value_or(PresenceActivity{});
            return QStringList{activity.details, activity.state, activity.imageUrl.section(u'/', -1)}.join(u'|');
        };
        const auto open = [&](const char *name) {
            player.open(QUrl::fromLocalFile(pathOf(name)), 0, QStringLiteral("Web"));
            QTest::qWait(100);
            engine.setHasVideo(true);
        };
        open("Show S02E03.mkv");
        QCOMPARE(shown(), QStringLiteral("Show|Season 2 · Episode 3|")); // Not looked up.
        anime.setOnline(true);
        QTRY_COMPARE(shown(), QStringLiteral("Show|Season 2 · Episode 3 of 4|2.jpg"));
        player.togglePlay();
        QCOMPARE(presence.activity()->state, QStringLiteral("Season 2 · Episode 3 of 4 · Paused"));
        presence.setHideTitles(true);
        QVERIFY(!shown().contains(u"Show") && !shown().contains(u"jpg"));
        presence.setHideTitles(false);
        open("Other S01E01.mkv");
        QCOMPARE(shown(), QStringLiteral("Other|Episode 1|"));

        // The engine only plays files, so one stands for a stream.
        const auto stream = [&](const StreamedEpisode &episode) {
            StreamRequest request;
            request.source = QUrl::fromLocalFile(pathOf("web.mkv"));
            request.episode = episode;
            episodes.expect(request);
            open("web.mkv");
            return shown();
        };
        QCOMPARE(stream({QStringLiteral("Show (Dub)"), 0, 2, 3}), QStringLiteral("Show|Episode 2 of 3|1.jpg"));
        QCOMPARE(stream({QStringLiteral("Show"), 2, 3, 4}), QStringLiteral("Show|Season 2 · Episode 3 of 4|3.jpg"));
        anime.setTitles(AnimeController::EnglishTitles);
        QCOMPARE(shown(), QStringLiteral("Show Season 2 Part 2 in English|Episode 1 of 2|3.jpg"));
        QCOMPARE(stream({QStringLiteral("Odd"), 0, 2, 3}), QStringLiteral("Odd|Episode 2|"));
        QCOMPARE(stream({QStringLiteral("A film"), 0, 1, 0}), QStringLiteral("Web||"));
    }

    void noticesWatchedStreams()
    {
        FakePlaybackEngine engine;
        JsonSettingsStore settings{QString()};
        PlaybackController player(engine, settings);
        StreamedEpisodeKeeper keeper(player);
        QSignalSpy watched(&keeper, &StreamedEpisodeKeeper::watched);
        engine.setFileDuration(100'000);
        // The engine only plays what exists.
        const QUrl source = QUrl::fromLocalFile(QCoreApplication::applicationFilePath());
        const auto play = [&](int seconds) {
            player.open(source);
            QTRY_COMPARE(engine.state(), PlaybackState::Playing);
            engine.setHasVideo(true);
            for (int i = 0; i < seconds; ++i)
                engine.advance(1000);
        };
        play(95); // Something else.
        QCOMPARE(watched.size(), 0);
        keeper.expect({.source = source, .title = {}, .headers = {}, .subtitles = {}, .audio = {}, .episode = {QStringLiteral("Show"), 0, 4, 12}});
        play(85);
        QCOMPARE(watched.size(), 0);
        for (int i = 0; i < 9; ++i)
            engine.advance(1000);
        QCOMPARE(watched.size(), 1);
        QCOMPARE(watched.at(0).at(0).value<StreamedEpisode>().number, 4);
    }

    void signsInAndUsesTheList()
    {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        QList<QByteArray> asked;
        bool isExpired = false;
        connect(&server, &QTcpServer::newConnection, this, [&] {
            QTcpSocket *socket = server.nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, socket, [&, socket, request = QByteArray()]() mutable {
                request += socket->readAll();
                const qsizetype end = request.indexOf("\r\n\r\n");
                const qsizetype length = request.toLower().indexOf("content-length: ");
                if (end < 0 || request.size() < end + 4 + request.mid(length + 16).split('\r').constFirst().toInt())
                    return;
                asked.append(request);
                QByteArray body = R"({"data":{"Viewer":{"id":7,"name":"Rimuru"}}})";
                if (request.contains("MediaListCollection"))
                    body = R"({"data":{"MediaListCollection":{"lists":[{"entries":[{"mediaId":5,"status":"PAUSED","progress":3}]},{"entries":[{"mediaId":6,"status":"REPEATING","progress":1}]}]}}})";
                if (request.contains("SaveMediaListEntry"))
                    body = R"({"data":{"SaveMediaListEntry":{"mediaId":5,"status":"CURRENT","progress":4}}})";
                if (isExpired)
                    body = R"({"data":null,"errors":[{"message":"Invalid token","status":400}]})";
                socket->write("HTTP/1.1 " + QByteArray(isExpired ? "400 Bad Request" : "200 OK") + "\r\nConnection: close\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body);
                socket->disconnectFromHost();
            });
        });
        AniListClient client({.address = QUrl(QStringLiteral("http:") + QStringLiteral("//127.0.0.1:%1/").arg(server.serverPort())), .gapMs = 0});
        MemorySecrets secrets;
        AniListAccount account(client, secrets, {});
        QSignalSpy browser(&account, &IAnimeAccount::browserRequested);
        QSignalSpy problems(&account, &IAnimeAccount::problem);
        account.signIn();
        QCOMPARE(problems.size(), 1); // No ID yet.
        QVERIFY(account.needsClientId());
        QVERIFY(!AniListAccount(client, secrets, QStringLiteral("1")).needsClientId());
        account.setClientId(QStringLiteral(" 42 "));
        account.signIn();
        QCOMPARE(browser.size(), 1);
        QVERIFY(account.isSigningIn());
        const QUrlQuery query(browser.at(0).at(0).toUrl());
        QCOMPARE(query.queryItemValue(QStringLiteral("client_id")), QStringLiteral("42"));
        QCOMPARE(query.queryItemValue(QStringLiteral("response_type")), QStringLiteral("token"));

        const auto browse = [](const QByteArray &method, const QByteArray &path, const QByteArray &body) {
            QTcpSocket socket;
            socket.connectToHost(QHostAddress::LocalHost, AniListAccount::kPort);
            socket.write(method + ' ' + path + " HTTP/1.1\r\nHost: x\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body);
            QByteArray answer;
            QDeadlineTimer deadline(3000);
            while (socket.state() != QAbstractSocket::UnconnectedState && !deadline.hasExpired()) {
                QTest::qWait(5);
                answer += socket.readAll();
            }
            return answer + socket.readAll();
        };
        const QByteArray page = browse("GET", "/callback", {});
        const QByteArray proof = page.mid(page.indexOf("'page=") + 6, 32);
        QCOMPARE(proof, query.queryItemValue(QStringLiteral("state")).toLatin1());
        QVERIFY(browse("GET", "/other", {}).startsWith("HTTP/1.1 404"));
        QVERIFY(browse("POST", "/finish", "page=guess&access_token=evil").startsWith("HTTP/1.1 403"));
        QVERIFY(!account.isSignedIn());
        QVERIFY(browse("POST", "/finish", "page=" + proof + "&access_token=a.b-c_d&token_type=Bearer&expires_in=1").startsWith("HTTP/1.1 200"));
        QVERIFY(account.isSignedIn());
        QVERIFY(!account.isSigningIn());
        QCOMPARE(AniListAccount(client, secrets, {}).isSignedIn(), true); // Kept.

        std::optional<IAnimeAccount::List> list;
        account.loadList([&](const std::optional<IAnimeAccount::List> &answer) { list = answer; });
        QTRY_VERIFY(list);
        QCOMPARE(list->userName, QStringLiteral("Rimuru"));
        QCOMPARE(list->entries.size(), 2);
        QCOMPARE(list->entries.value(5).status, Remote::Paused);
        QCOMPARE(list->entries.value(6).status, Remote::Rewatching);
        QVERIFY(asked.constLast().contains("Bearer a.b-c_d"));
        QVERIFY(asked.constLast().contains(R"("user":7)"));

        std::optional<IAnimeAccount::Entry> saved;
        account.save(5, {.status = Remote::Watching, .progress = 4}, [&](const std::optional<IAnimeAccount::Entry> &answer) { saved = answer; });
        QTRY_VERIFY(saved);
        QCOMPARE(saved->progress, 4);
        QVERIFY(asked.constLast().contains(R"("variables":{"id":5,"progress":4,"status":"CURRENT"})"));
        account.save(5, {.status = Remote::Paused, .progress = {}}, [](const auto &) {});
        QTRY_VERIFY(asked.constLast().contains(R"("variables":{"id":5,"status":"PAUSED"})"));

        isExpired = true;
        bool hasFailed = false;
        account.loadList([&](const std::optional<IAnimeAccount::List> &answer) { hasFailed = !answer; });
        QTRY_VERIFY(hasFailed);
        QVERIFY(!account.isSignedIn());
        QVERIFY(!secrets.values.contains(QStringLiteral("anilist/accessToken")));
    }
};

QTEST_GUILESS_MAIN(TestAnimeSync)
#include "tst_animesync.moc"
