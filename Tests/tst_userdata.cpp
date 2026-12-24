#include "Controllers/ArtistController.h"
#include "Controllers/HistoryController.h"
#include "Controllers/PlaybackController.h"
#include "Controllers/PlaylistController.h"
#include "Controllers/StatsController.h"
#include "Controllers/VideoController.h"
#include "JsonSettingsStore.h"
#include "Migrator.h"
#include "Services/HistoryRecorder.h"
#include "Services/QueueKeeper.h"
#include "Services/StoreRunner.h"
#include "Services/VideoProgressKeeper.h"
#include "SqliteStore.h"
#include "Support/FakePlaybackEngine.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace tempest;

class TestUserData : public QObject {
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> m_dir;

    QString database() const { return m_dir->filePath(QStringLiteral("library.db")); }

    StoreRunner::OpenStore opener() const
    {
        return [path = database()] { return std::make_unique<SqliteStore>(path); };
    }

    /// Adds tracks named after the letters, and returns their IDs.
    QStringList addTracks(const QString &names) const
    {
        SqliteStore store(database());
        store.library().transaction([&] {
            for (const QChar name : names) {
                TrackMetadata track{.title = name, .artists = {QStringLiteral("Rimuru")}, .album = QStringLiteral("Album ") + name};
                track.codec = QStringLiteral("FLAC");
                track.durationMs = 10'000;
                store.library().saveTrack({filePath(name), 1, 1}, QByteArray(1, name.toLatin1()), track, {}, {});
            }
        });
        QStringList ids;
        for (const TrackItem &track : store.library().tracks({}))
            ids.append(track.id);
        return ids;
    }

    /// The fake engine plays any file that exists.
    QString filePath(QChar name) const
    {
        const QString path = m_dir->filePath(name + QStringLiteral(".flac"));
        QFile file(path);
        return file.open(QIODevice::WriteOnly) ? path : QString();
    }

    static QString names(QAbstractItemModel *model)
    {
        QString result;
        for (int i = 0; i < model->rowCount(); ++i)
            result += model->data(model->index(i, 0), model->roleNames().key("title")).toString();
        return result;
    }

private slots:
    void init() { m_dir = std::make_unique<QTemporaryDir>(); }

    void ranksStaySortedAndShort()
    {
        QStringList ranks;
        for (int i = 0; i < 5000; ++i)
            ranks.append(rankBetween(ranks.isEmpty() ? QString() : ranks.constLast(), {}));
        QCOMPARE(ranks.constLast().size(), 4);
        for (int i = 0; i < 200; ++i) { // Always into the same gap.
            ranks.insert(1, rankBetween(ranks.at(0), ranks.at(1)));
            ranks.insert(0, rankBetween({}, ranks.at(0)));
        }
        QVERIFY(std::ranges::is_sorted(ranks));
        QVERIFY(std::ranges::adjacent_find(ranks) == ranks.cend());
    }

    void upgradesOlderDatabases()
    {
        {
            Database old(database());
            migrate(old, builtInMigrations().first(1));
            old.execute(QStringLiteral("INSERT INTO playback_history(id, title_snapshot, started_at, created_at, updated_at) "
                                       "VALUES ('h', 'Old', 1, 1, 1)"));
        }
        SqliteStore store(database(), database() + QStringLiteral(".backup"));
        QCOMPARE(store.user().history({}, 10).constFirst().title, QStringLiteral("Old"));
        QVERIFY(QFile::exists(database() + QStringLiteral(".backup")));
    }

    void managesPlaylists()
    {
        const QStringList ids = addTracks(QStringLiteral("abc"));
        StoreRunner runner(opener());
        PlaylistController playlists(runner);
        playlists.create(QStringLiteral("   "));
        playlists.create(QStringLiteral(" Mix "), ids);
        playlists.create(QStringLiteral("Empty"));
        QTRY_COMPARE(playlists.playlists()->rowCount(), 2);
        const auto idAt = [&](int row) {
            return playlists.playlists()->data(playlists.playlists()->index(row, 0), Qt::UserRole).toString();
        };
        const QString mix = idAt(0);

        playlists.open(mix);
        QCOMPARE(playlists.openName(), QStringLiteral("Mix"));
        QTRY_COMPARE(names(playlists.tracks()), QStringLiteral("abc"));
        playlists.moveRow(0, 2);
        QTRY_COMPARE(names(playlists.tracks()), QStringLiteral("bca"));
        playlists.moveRow(2, 1);
        QTRY_COMPARE(names(playlists.tracks()), QStringLiteral("bac"));
        playlists.addTracks(mix, {ids.at(0)}); // The same track again is allowed.
        QTRY_COMPARE(names(playlists.tracks()), QStringLiteral("baca"));
        playlists.removeRow(1);
        QTRY_COMPARE(names(playlists.tracks()), QStringLiteral("bca"));

        QSignalSpy play(&playlists, &PlaylistController::playRequested);
        playlists.play(1);
        QCOMPARE(play.size(), 1);

        playlists.move(0, 1);
        QTRY_COMPARE(idAt(1), mix);
        playlists.rename(mix, QStringLiteral("Renamed"));
        QTRY_COMPARE(playlists.openName(), QStringLiteral("Renamed"));

        // Out to a file and back in.
        QSignalSpy notice(&playlists, &PlaylistController::notice);
        const QUrl file = QUrl::fromLocalFile(m_dir->filePath(QStringLiteral("Exported 大.m3u8")));
        playlists.exportTo(file);
        QCOMPARE(notice.size(), 1);
        playlists.importFrom(file);
        QTRY_COMPARE(playlists.playlists()->rowCount(), 3);
        playlists.open(idAt(2));
        QCOMPARE(playlists.openName(), QStringLiteral("Exported 大"));
        QTRY_COMPARE(names(playlists.tracks()), QStringLiteral("bca"));
        playlists.importFrom(QUrl::fromLocalFile(m_dir->filePath(QStringLiteral("absent.m3u"))));
        QCOMPARE(notice.size(), 3);

        playlists.remove(idAt(2));
        QVERIFY(playlists.openId().isEmpty());
        QTRY_COMPARE(playlists.playlists()->rowCount(), 2);
    }

    void remembersFavorites()
    {
        const QStringList ids = addTracks(QStringLiteral("ab"));
        {
            StoreRunner runner(opener());
            PlaylistController playlists(runner);
            playlists.setFavorite(ids.at(1), true);
            QVERIFY(playlists.isFavorite(ids.at(1))); // At once.
        }
        StoreRunner runner(opener());
        PlaylistController playlists(runner);
        QTRY_COMPARE(playlists.favoriteCount(), 1);
        playlists.open(QStringLiteral("favorites"));
        QTRY_COMPARE(names(playlists.tracks()), QStringLiteral("b"));
        playlists.removeRow(0);
        QTRY_COMPARE(names(playlists.tracks()), QString());
        QCOMPARE(playlists.favoriteCount(), 0);
    }

    void recordsWhatWasPlayed()
    {
        const QStringList ids = addTracks(QStringLiteral("ab"));
        StoreRunner runner(opener());
        FakePlaybackEngine engine;
        JsonSettingsStore settings{QString()};
        PlaybackController player(engine, settings);
        HistoryController history(runner);
        auto recorder = std::make_unique<HistoryRecorder>(player, runner);
        connect(recorder.get(), &HistoryRecorder::recorded, &history, &HistoryController::reload);
        connect(&history, &HistoryController::openRequested, &player,
                [&player](const QUrl &file) { player.open(file); });

        SqliteStore store(database());
        const auto playFor = [&](int seconds) {
            QTRY_COMPARE(engine.state(), PlaybackState::Playing);
            for (int i = 0; i < seconds; ++i)
                engine.advance(1000);
        };
        player.playTracks(store.user().tracksById(ids), 0);
        playFor(2); // Skipped.
        player.next();
        playFor(10); // To its end.
        QTRY_COMPARE(names(history.items()), QStringLiteral("b"));
        QCOMPARE(store.user().history({}, 10).constFirst().completed, true);
        QCOMPARE(names(history.recentTracks()), QStringLiteral("b"));
        QCOMPARE(history.recentAlbums()->rowCount(), 2);

        // A file outside the library, closed half way.
        const QString outside = filePath(u'v');
        player.open(QUrl::fromLocalFile(outside));
        engine.setHasVideo(true);
        playFor(6);
        recorder.reset();
        QTRY_COMPARE(store.user().history(MediaKind::Video, 10).size(), 1);
        history.setFilter(HistoryController::Videos);
        QTRY_COMPARE(names(history.items()), QStringLiteral("v"));
        const HistoryItem video = store.user().history(MediaKind::Video, 10).constFirst();
        QCOMPARE(video.endPositionMs, 6000);
        QCOMPARE(video.completed, false);
        QCOMPARE(video.path, outside);

        player.stop();
        history.play(0);
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);
        history.remove(0);
        QTRY_COMPARE(history.items()->rowCount(), 0);
        history.clear();
        history.setFilter(HistoryController::All);
        QTRY_COMPARE(history.items()->rowCount(), 0);
        QTRY_VERIFY(store.user().history({}, 10).isEmpty());
    }

    void countsWhatWasPlayed()
    {
        const QStringList ids = addTracks(QStringLiteral("ab"));
        const QDateTime now = QDateTime::currentDateTime();
        {
            SqliteStore store(database());
            TrackMetadata duet{.title = QStringLiteral("d"), .artists = {QStringLiteral("Rimuru"), QStringLiteral("Shion")}};
            duet.codec = QStringLiteral("FLAC");
            duet.durationMs = 10'000;
            store.library().transaction([&] { store.library().saveTrack({filePath(u'd'), 1, 1}, "d", duet, {}, {}); });
            QString duetId;
            for (const TrackItem &track : store.library().tracks({})) {
                if (track.title == u"d")
                    duetId = track.id;
            }
            int next = 0;
            const auto play = [&](const QString &trackId, const QString &path, MediaKind kind, int seconds, int daysAgo,
                                  bool completed = false) {
                HistoryItem item;
                item.id = QString::number(++next);
                item.trackId = trackId;
                item.path = path;
                item.title = path;
                item.kind = kind;
                item.startedAtMs = now.addDays(-daysAgo).toMSecsSinceEpoch();
                item.playedMs = qint64(seconds) * 1000;
                item.completed = completed;
                store.user().saveHistory(item);
            };
            play(ids.at(0), {}, MediaKind::Music, 60, 0);
            play(ids.at(1), {}, MediaKind::Music, 40, 0);
            play(ids.at(1), {}, MediaKind::Music, 10, 1, true); // Short, but to its end.
            play(ids.at(0), {}, MediaKind::Music, 10, 1); // Skipped: time, but no play.
            play(duetId, {}, MediaKind::Music, 30, 2);
            play(ids.at(0), {}, MediaKind::Music, 100, 10);
            play({}, QStringLiteral("C:/a.mkv"), MediaKind::Video, 500, 3);
            play({}, QStringLiteral("https://www.youtube.com/watch?v=x"), MediaKind::Video, 70, 3);
        }
        StoreRunner runner(opener());
        StatsController stats(runner);
        QSignalSpy changed(&stats, &StatsController::changed);
        stats.setRange(StatsController::Week);
        QTest::qWait(50);
        QCOMPARE(changed.count(), 0); // Not while nobody looks.
        stats.setActive(true);
        QTRY_COMPARE(changed.count(), 1);
        QCOMPARE(stats.musicMs(), 150'000.0);
        QCOMPARE(stats.videoMs(), 500'000.0);
        QCOMPARE(stats.youTubeMs(), 70'000.0);
        const auto list = [](const QVariantList &items) {
            QStringList texts;
            for (const QVariant &item : items) {
                const QVariantMap map = item.toMap();
                texts.append(map.value(QStringLiteral("title")).toString() + u' ' + map.value(QStringLiteral("plays")).toString());
            }
            return texts.join(u'|');
        };
        QCOMPARE(list(stats.tracks()), QStringLiteral("b 2|a 1|d 1"));
        QCOMPARE(list(stats.artists()), QStringLiteral("Rimuru 4|Shion 1"));
        QCOMPARE(list(stats.albums()), QStringLiteral("Album b 2|Album a 1"));
        QCOMPARE(list(stats.videos()), QStringLiteral("C:/a.mkv 1|https://www.youtube.com/watch?v=x 1"));
        QCOMPARE(stats.bars().size(), 7);
        QCOMPARE(stats.bars().at(6).toMap().value(QStringLiteral("music")).toDouble(), 100'000.0);
        QCOMPARE(stats.bars().at(3).toMap().value(QStringLiteral("youTube")).toDouble(), 70'000.0);

        stats.setRange(StatsController::AllTime);
        QTRY_COMPARE(stats.musicMs(), 250'000.0);
        QCOMPARE(stats.bars().size(), 12);

        QSignalSpy play(&stats, &StatsController::playRequested);
        const QString second = stats.tracks().at(1).toMap().value(QStringLiteral("title")).toString();
        stats.playTrack(1);
        QTRY_COMPARE(play.count(), 1);
        const auto queue = play.constFirst().at(0).value<QList<TrackItem>>();
        QCOMPARE(queue.size(), 3);
        QCOMPARE(queue.at(play.constFirst().at(1).toInt()).title, second);
    }

    void showsEverythingByAnArtist()
    {
        addTracks(QStringLiteral("ab"));
        {
            SqliteStore store(database());
            TrackMetadata duet{.title = QStringLiteral("d"), .artists = {QStringLiteral("Shion"), QStringLiteral("Earth, Wind")}};
            duet.album = QStringLiteral("Album a");
            duet.codec = QStringLiteral("FLAC");
            store.library().transaction([&] { store.library().saveTrack({filePath(u'd'), 1, 1}, "d", duet, {}, {}); });
            const QList<TrackItem> tracks = store.library().tracks({});
            const auto song = std::ranges::find(tracks, QStringLiteral("d"), &TrackItem::title);
            QCOMPARE(song->artists, duet.artists); // The comma does not split a name.
        }
        StoreRunner runner(opener());
        ArtistController artist(runner);
        QSignalSpy opened(&artist, &ArtistController::opened);
        artist.open(QStringLiteral("RIMURU"));
        QTRY_COMPARE(opened.count(), 1);
        QCOMPARE(artist.name(), QStringLiteral("Rimuru"));
        QCOMPARE(names(artist.tracks()), QStringLiteral("ab"));
        QCOMPARE(artist.albums()->rowCount(), 2);

        artist.open(QStringLiteral("Shion, Earth, Wind"), true); // As shown with the song.
        QTRY_COMPARE(opened.count(), 2);
        QCOMPARE(artist.name(), QStringLiteral("Shion"));
        QCOMPARE(names(artist.tracks()), QStringLiteral("d"));
        artist.open(QStringLiteral("Nobody"), true);
        QTest::qWait(50);
        QCOMPARE(opened.count(), 2);

        QVERIFY(artist.back());
        QTRY_COMPARE(artist.name(), QStringLiteral("Rimuru"));
        QVERIFY(!artist.back());
        QSignalSpy play(&artist, &ArtistController::playRequested);
        artist.play(1);
        QCOMPARE(play.count(), 1);
        QCOMPARE(play.constFirst().at(1).toInt(), 1);
    }

    void dividesTimeIntoBars()
    {
        const QDate today(2026, 3, 15);
        QCOMPARE(StatsController::barsFor(StatsController::Month, today).size(), 30);
        QCOMPARE(StatsController::barsFor(StatsController::Year, today).constFirst().start, QDate(2025, 4, 1));
        QCOMPARE(StatsController::barsFor(StatsController::AllTime, today).size(), 12);
        QCOMPARE(StatsController::barsFor(StatsController::AllTime, today, QDate(2024, 12, 31)).size(), 16);
        QList<StatsController::Bar> years = StatsController::barsFor(StatsController::AllTime, today, QDate(2023, 6, 1));
        QCOMPARE(years.size(), 4);
        const auto at = [](QDate day, QTime time) { return QDateTime(day, time).toMSecsSinceEpoch(); };
        StatsController::fill(years, {{at(QDate(2023, 12, 31), QTime(23, 59)), 5, PlaySource::Music},
                                      {at(QDate(2024, 1, 1), QTime(0, 0)), 7, PlaySource::Video},
                                      {at(QDate(2020, 1, 1), QTime(0, 0)), 9, PlaySource::Music}}); // Too old.
        QCOMPARE(years.at(0).ms[0], qint64(5));
        QCOMPARE(years.at(1).ms[1], qint64(7));
    }

    void continuesVideos()
    {
        const QStringList episodes{QStringLiteral("Show 10"), QStringLiteral("Show 2"), QStringLiteral("Show 1")};
        const auto pathOf = [&](const QString &name) { return m_dir->filePath(name + QStringLiteral(".mkv")); };
        {
            SqliteStore store(database());
            for (const QString &name : episodes) {
                QFile file(pathOf(name));
                QVERIFY(file.open(QIODevice::WriteOnly));
                store.library().saveVideo({pathOf(name), 1, 1}, name.toUtf8(), name,
                                          {.durationMs = 100'000, .width = 1920, .height = 800,
                                           .codec = QStringLiteral("hevc"), .picture = {}},
                                          {}, {});
            }
        }
        StoreRunner runner(opener());
        FakePlaybackEngine engine;
        JsonSettingsStore settings{QString()};
        PlaybackController player(engine, settings);
        VideoController videos(runner);
        auto keeper = std::make_unique<VideoProgressKeeper>(player, runner);
        connect(keeper.get(), &VideoProgressKeeper::settled, &videos, &VideoController::reload);
        connect(&videos, &VideoController::openRequested, &player, &PlaybackController::open);
        engine.setFileDuration(100'000);
        QSignalSpy resumed(&videos, &VideoController::resumed);
        const auto watch = [&](const QString &name, int seconds) {
            const QUrl file = QUrl::fromLocalFile(pathOf(name));
            videos.open(file, name);
            QTRY_COMPARE(player.source(), file);
            QTRY_COMPARE(engine.state(), PlaybackState::Playing);
            engine.setHasVideo(true);
            for (int i = 0; i < seconds; ++i)
                engine.advance(1000);
        };

        QTRY_COMPARE(names(videos.videos()), QStringLiteral("Show 1Show 2Show 10"));
        QCOMPARE(videos.countIn(m_dir->path()), 3);
        const QModelIndex first = videos.videos()->index(0, 0);
        QCOMPARE(first.data(videos.videos()->roleNames().key("details")).toString(), QStringLiteral("1080p HEVC"));
        QCOMPARE(videos.unfinished()->rowCount(), 0);

        watch(QStringLiteral("Show 1"), 30);
        QCOMPARE(player.title(), QStringLiteral("Show 1"));
        SqliteStore store(database());
        // Already stored in case the computer fails now.
        QTRY_VERIFY(store.user().videoProgress(pathOf(QStringLiteral("Show 1"))).positionMs >= 25'000);
        watch(QStringLiteral("Show 2"), 5); // Only a look.
        watch(QStringLiteral("Show 10"), 95); // All but the credits.
        player.stop();
        QTRY_COMPARE(names(videos.unfinished()), QStringLiteral("Show 1"));
        QCOMPARE(resumed.count(), 0);

        videos.setFilter(VideoController::Watched);
        QTRY_COMPARE(names(videos.videos()), QStringLiteral("Show 10"));
        videos.setFilter(VideoController::Unwatched);
        QCOMPARE(names(videos.videos()), QStringLiteral("Show 2"));
        videos.setFilter(VideoController::InProgress);
        QCOMPARE(names(videos.videos()), QStringLiteral("Show 1"));
        videos.setFilter(VideoController::All);
        videos.setSearchText(QStringLiteral("SHOW 1"));
        QCOMPARE(names(videos.videos()), QStringLiteral("Show 1Show 10"));

        watch(QStringLiteral("Show 1"), 1);
        QCOMPARE(resumed.count(), 1);
        QCOMPARE(resumed.constFirst().constFirst().toLongLong(), 30'000);
        QCOMPARE(player.position(), 31'000);
        keeper.reset(); // As when the application closes.
        QTRY_COMPARE(store.user().videoProgress(pathOf(QStringLiteral("Show 1"))).positionMs, 31'000);

        videos.setWatched(first.data(Qt::UserRole).toString(), true);
        QTRY_COMPARE(videos.unfinished()->rowCount(), 0);
        videos.startOver(QUrl::fromLocalFile(pathOf(QStringLiteral("Show 1"))), QStringLiteral("Show 1"));
        QCOMPARE(player.position(), 0);

        // The folder plays on, after a countdown.
        connect(&player, &PlaybackController::mediaChanged, &videos, [&] { videos.setCurrent(player.source()); });
        connect(&player, &PlaybackController::finished, &videos, &VideoController::finish);
        videos.setCurrent(player.source());
        QVERIFY(videos.hasNext());
        QVERIFY(!videos.hasPrevious());
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);
        engine.advance(100'000);
        QCOMPARE(videos.upNext(), QStringLiteral("Show 2"));
        QCOMPARE(videos.countdown(), VideoController::kCountdownSeconds);
        QTRY_COMPARE_WITH_TIMEOUT(videos.countdown(), VideoController::kCountdownSeconds - 1, 2000);
        videos.cancelUpNext();
        QVERIFY(videos.upNext().isEmpty());
        videos.playNext();
        QTRY_COMPARE(player.source(), QUrl::fromLocalFile(pathOf(QStringLiteral("Show 2"))));
        QVERIFY(videos.upNext().isEmpty()); // Not counted down twice.

        // The last of the folder ends it, unless the folder loops.
        videos.playNext();
        QTRY_COMPARE(player.source(), QUrl::fromLocalFile(pathOf(QStringLiteral("Show 10"))));
        QVERIFY(!videos.hasNext());
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);
        engine.advance(100'000);
        QVERIFY(videos.upNext().isEmpty());
        videos.setRepeat(VideoController::RepeatFolder);
        QVERIFY(videos.hasNext());
        videos.finish();
        QCOMPARE(videos.upNext(), QStringLiteral("Show 1"));

        // Looping one video starts it again at once.
        videos.setRepeat(VideoController::RepeatOne);
        videos.cancelUpNext();
        player.stop();
        videos.finish();
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);
        QCOMPARE(player.source(), QUrl::fromLocalFile(pathOf(QStringLiteral("Show 10"))));
        QCOMPARE(player.position(), 0);
    }

    void streamedEpisodesPlayOn()
    {
        StoreRunner runner(opener());
        VideoController videos(runner);
        QSignalSpy requested(&videos, &VideoController::streamedRequested);
        const QUrl first(QStringLiteral("https://a.example/1"));
        videos.setStreamed(first, {}, QStringLiteral("Episode 2"));
        QVERIFY(!videos.hasNext()); // Not playing yet.
        videos.setCurrent(first);
        QVERIFY(videos.hasNext());
        QVERIFY(!videos.hasPrevious());

        videos.finish(); // The connection was lost.
        QVERIFY(videos.upNext().isEmpty());
        videos.setStreamedSeen();
        videos.finish();
        QCOMPARE(videos.upNext(), QStringLiteral("Episode 2"));
        videos.cancelUpNext();
        QCOMPARE(requested.size(), 0);
        videos.finish();
        QTRY_COMPARE_WITH_TIMEOUT(requested.size(), 1, 8000);
        QCOMPARE(requested.last()[0].toInt(), 1);
        QVERIFY(videos.upNext().isEmpty());

        // Switched off, only the button goes on.
        videos.setAutoNext(false);
        videos.finish();
        QVERIFY(videos.upNext().isEmpty());
        videos.playNext();
        QCOMPARE(requested.size(), 2);
        videos.playPrevious();
        QCOMPARE(requested.size(), 2);
        videos.setRepeat(VideoController::RepeatOne);
        videos.finish();
        QCOMPARE(requested.last()[0].toInt(), 0);

        // The last one, and then something else.
        videos.setRepeat(VideoController::RepeatOff);
        videos.setAutoNext(true);
        const QUrl second(QStringLiteral("https://a.example/2"));
        videos.setStreamed(second, QStringLiteral("Episode 1"), {});
        videos.setCurrent(second);
        QVERIFY(videos.hasPrevious());
        QVERIFY(!videos.hasNext());
        videos.setStreamedSeen();
        videos.finish();
        QVERIFY(videos.upNext().isEmpty());
        videos.setCurrent(QUrl(QStringLiteral("https://b.example/")));
        QVERIFY(!videos.hasPrevious());
    }

    void groupsSeriesAndFilms()
    {
        const QStringList files{
            QStringLiteral("Show/Season 1/Show S01E01 - Begin.mkv"), QStringLiteral("Show/Season 1/Show S01E02.mkv"),
            QStringLiteral("Show/Season 1/Show S01E02 720p.mkv"),    QStringLiteral("Show/Season 2/Show S02E01.mkv"),
            QStringLiteral("Show/Specials/Show S00E01.mkv"),         QStringLiteral("Films/Metropolis (1927).mkv"),
            QStringLiteral("Clip.mkv"),
        };
        {
            SqliteStore store(database());
            for (const QString &file : files) {
                const QString path = m_dir->filePath(file);
                store.library().saveVideo({path, 1, 1}, path.toUtf8(), file, {.durationMs = 100'000, .width = 0, .height = 0, .codec = {}, .picture = {}}, {}, {});
            }
        }
        StoreRunner runner(opener());
        VideoController videos(runner);
        const auto open = [&](const QString &file) { videos.setCurrent(QUrl::fromLocalFile(m_dir->filePath(file))); };
        const auto played = [spy = std::make_shared<QSignalSpy>(&videos, &VideoController::openRequested)] {
            return spy->wait(2000) ? spy->constLast().at(2).toString() : QString();
        };
        QTRY_COMPARE(videos.total(), 7);
        QCOMPARE(videos.seriesTotal(), 1);
        QCOMPARE(videos.filmTotal(), 1);
        videos.setView(VideoController::Films);
        QCOMPARE(names(videos.videos()), QStringLiteral("Metropolis (1927)"));
        videos.setView(VideoController::Others);
        QCOMPARE(names(videos.videos()), QStringLiteral("Clip.mkv"));
        videos.setView(VideoController::Series);
        QCOMPARE(names(videos.series()), QStringLiteral("Show"));
        videos.setSearchText(QStringLiteral("begin"));
        QCOMPARE(videos.series()->rowCount(), 1);
        videos.setSearchText(QStringLiteral("metropolis"));
        QCOMPARE(videos.series()->rowCount(), 0);
        videos.setSearchText({});

        SeriesController &series = *videos.opened();
        QVERIFY(!series.isOpen());
        videos.openSeries(videos.series()->index(0, 0).data(Qt::UserRole).toString());
        QVERIFY(series.isOpen());
        QCOMPARE(series.seasons(), (QList<int>{1, 2, 0}));
        QCOMPARE(series.season(), 1);
        QCOMPARE(series.episodes()->rowCount(), 3);
        QCOMPARE(series.nextLabel(), QStringLiteral("S1 E1"));
        series.playNext();
        QCOMPARE(played(), QStringLiteral("Show S1 E1 · Begin"));

        // A series plays on across its seasons, with each episode only once.
        open(files.at(0));
        QVERIFY(!videos.hasPrevious());
        videos.playNext();
        QCOMPARE(played(), QStringLiteral("Show S1 E2"));
        for (const int file : {1, 2}) {
            open(files.at(file));
            videos.playNext();
            QCOMPARE(played(), QStringLiteral("Show S2 E1"));
            videos.playPrevious();
            QCOMPARE(played(), QStringLiteral("Show S1 E1 · Begin"));
        }
        open(files.at(4));
        QVERIFY(!videos.hasNext());
        open(files.at(5));
        QVERIFY(!videos.hasNext());

        // After a watched season comes the next one.
        QVERIFY(!series.seasonWatched());
        series.setSeasonWatched(true);
        QTRY_VERIFY(series.seasonWatched());
        QCOMPARE(series.watchedCount(), 3);
        QCOMPARE(series.season(), 1);
        QCOMPARE(series.nextLabel(), QStringLiteral("S2 E1"));
        videos.setFilter(VideoController::InProgress);
        QCOMPARE(videos.series()->rowCount(), 1);
        videos.setFilter(VideoController::Watched);
        QCOMPARE(videos.series()->rowCount(), 0);
        for (const int season : {2, 0}) {
            series.setSeason(season);
            series.setSeasonWatched(true);
            QTRY_VERIFY(series.seasonWatched());
        }
        QCOMPARE(videos.series()->rowCount(), 1);
        series.setSeasonWatched(false);
        QTRY_VERIFY(!series.seasonWatched());
        QCOMPARE(series.nextLabel(), QStringLiteral("S0 E1"));
        series.close();
        QVERIFY(!series.isOpen());
        QCOMPARE(series.episodes()->rowCount(), 0);
    }

    void restoresTheQueue()
    {
        const QStringList ids = addTracks(QStringLiteral("abc"));
        JsonSettingsStore settings{QString()};
        {
            StoreRunner runner(opener());
            FakePlaybackEngine engine;
            PlaybackController player(engine, settings);
            QueueKeeper keeper(player, runner, settings);
            player.playTracks(SqliteStore(database()).user().tracksById(ids), 1);
        }
        StoreRunner runner(opener());
        FakePlaybackEngine engine;
        PlaybackController player(engine, settings);
        QueueKeeper keeper(player, runner, settings);
        QTRY_COMPARE(names(player.queue()), QStringLiteral("abc"));
        QCOMPARE(player.title(), QStringLiteral("b"));
        QCOMPARE(engine.state(), PlaybackState::Stopped);
        player.togglePlay();
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);
        QVERIFY(player.hasNext());
    }
};

QTEST_GUILESS_MAIN(TestUserData)
#include "tst_userdata.moc"
