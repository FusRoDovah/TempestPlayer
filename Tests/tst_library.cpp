#include "Library/ArtistNames.h"
#include "Services/FolderPlaylists.h"
#include "Services/LibraryScanner.h"
#include "SqliteStore.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

using namespace tempest;

/// "Music" as text: title|artist|album|album artist|genre|track number
class TextFiles final : public IMediaFiles {
public:
    int filesRead = 0;

    std::optional<TrackMetadata> readMetadata(const QString &path) override
    {
        ++filesRead;
        const QStringList parts = QString::fromUtf8(contentHash(path)).split(u'|');
        if (parts.size() != 6)
            return std::nullopt;
        TrackMetadata track;
        track.title = parts[0];
        track.artists = parts[1].split(u'&', Qt::SkipEmptyParts);
        track.album = parts[2];
        track.albumArtist = parts[3];
        track.genres = parts[4].split(u'&', Qt::SkipEmptyParts);
        track.trackNumber = parts[5].toInt();
        track.codec = QFileInfo(path).suffix().toUpper();
        track.durationMs = 1000;
        return track;
    }
    QByteArray contentHash(const QString &path) override
    {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }
    QString cacheArtwork(const QByteArray &data) override { return QString::fromUtf8(data); }
    QByteArray folderArtwork(const QString &path) override { return contentHash(path + QStringLiteral("/cover.jpg")); }
};

/// A video is a text that starts with "video".
class TextVideos final : public IVideoFiles {
public:
    std::optional<VideoMetadata> readVideo(const QString &path) override
    {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly) || !file.readAll().startsWith("video"))
            return std::nullopt;
        return VideoMetadata{.durationMs = 60'000, .width = 1920, .height = 800, .codec = QStringLiteral("hevc"),
                             .picture = "picture"};
    }
};

class TestLibrary : public QObject {
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<SqliteStore> m_database;
    ILibraryStore *m_store = nullptr;
    TextFiles m_files;
    TextVideos m_videos;

    QString path(const QString &name) const { return m_dir->filePath(QStringLiteral("Music/") + name); }

    void write(const QString &name, const QString &content) const
    {
        QDir().mkpath(QFileInfo(path(name)).absolutePath());
        QFile file(path(name));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(content.toUtf8());
    }

    ScanResult scan() { return LibraryScanner(*m_store, m_files).scan({}); }

    QStringList titles(const LibraryFilter &filter = {}, const std::optional<GroupRef> &group = {})
    {
        QStringList result;
        for (const TrackItem &track : m_store->tracks(filter, group))
            result.append(track.title);
        return result;
    }

    QString idOf(const QString &title)
    {
        for (const TrackItem &track : m_store->tracks({})) {
            if (track.title == title)
                return track.id;
        }
        return {};
    }

private slots:
    void findsFolderPlaylists()
    {
        const auto song = [](const QString &path, const QString &album) {
            return TrackItem{.id = path, .title = {}, .artist = {}, .album = album, .path = path, .codec = QStringLiteral("MP3"),
                             .artworkKey = {}, .durationMs = 1000};
        };
        const QList<TrackItem> tracks{
            song("E:/DL/Mix 10/b.mp3", "One"), song("E:/DL/Mix 10/a.mp3", "Two"),
            song("E:/DL/Album/1.mp3", "Same"), song("E:/DL/Album/2.mp3", "same"),
            song("E:/DL/Mix 2/x.mp3", "One"), song("E:/DL/Mix 2/y.mp3", "Three"),
            song("E:/Other/Mixed/x.mp3", "One"), song("E:/Other/Mixed/y.mp3", "Two"),
        };
        const QList<FolderPlaylist> found = findFolderPlaylists(tracks, [](const QString &folder) { return folder.startsWith(u"E:/DL"); });
        QCOMPARE(found.size(), 2); // One album, and an unmarked folder, are left out.
        QCOMPARE(found.at(0).playlist.name, QStringLiteral("Mix 2"));
        QCOMPARE(found.at(1).playlist.name, QStringLiteral("Mix 10"));
        QCOMPARE(found.at(1).playlist.id, QStringLiteral("folder:E:/DL/Mix 10"));
        QCOMPARE(found.at(1).tracks.at(0).path, QStringLiteral("E:/DL/Mix 10/a.mp3"));
        QCOMPARE(found.at(1).playlist.trackCount, 2);
        QCOMPARE(found.at(1).playlist.durationMs, 2000);
        QCOMPARE(found.at(1).playlist.codec, QStringLiteral("MP3"));

        QTemporaryDir dir;
        QVERIFY(!isTempestDlFolder(dir.path()));
        QFile ini(dir.filePath(QStringLiteral("desktop.ini")));
        QVERIFY(ini.open(QIODevice::WriteOnly));
        ini.write("[.ShellClassInfo]\r\nIconResource=folder-cover-be58fd1298.ico,0\r\n");
        ini.close();
        QVERIFY(isTempestDlFolder(dir.path()));
    }

    void separatesArtists()
    {
        const auto separate = [](const QStringList &names) { return separateArtists(names).join(u'|'); };
        // Several values are taken as they are.
        QCOMPARE(separate({"Eurythmics", "Annie Lennox", "Dave Stewart", "annie lennox"}),
                 QStringLiteral("Eurythmics|Annie Lennox|Dave Stewart"));
        // One text is only split where no name is cut apart.
        QCOMPARE(separate({"Simon & Garfunkel"}), QStringLiteral("Simon & Garfunkel"));
        QCOMPARE(separate({"Earth, Wind & Fire"}), QStringLiteral("Earth, Wind & Fire"));
        QCOMPARE(separate({"AC/DC"}), QStringLiteral("AC/DC"));
        QCOMPARE(separate({"Daft Punk feat. Pharrell Williams"}), QStringLiteral("Daft Punk|Pharrell Williams"));
        QCOMPARE(separate({"A FT. B; C / D"}), QStringLiteral("A|B|C|D"));
        QCOMPARE(separate({"Artist Featuring Someone"}), QStringLiteral("Artist|Someone"));
        QCOMPARE(separate({" ", ""}), QString());
    }

    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        m_database = std::make_unique<SqliteStore>(m_dir->filePath(QStringLiteral("library.db")));
        m_store = &m_database->library();
        QVERIFY(QDir().mkpath(path({})));
        m_store->addFolder(path({}));
        m_files.filesRead = 0;
    }

    void cleanup()
    {
        m_database.reset();
        m_dir.reset();
    }

    void importsVideos()
    {
        const auto scanAll = [&] { return LibraryScanner(*m_store, m_files, &m_videos).scan({}); };
        write(QStringLiteral("Films/Scarlet.Bond_1080p.MKV"), QStringLiteral("video 1"));
        write(QStringLiteral("Films/Song.mp4"), QStringLiteral("Dawn|Shion|Mix|||1")); // Only music inside.
        write(QStringLiteral("Films/broken.mkv"), QStringLiteral("nothing"));
        QCOMPARE(scan().added, 0); // Without something to read videos.

        ScanResult result = scanAll();
        QCOMPARE(result.added, 2);
        QCOMPARE(result.unreadableFiles, QStringList{path(QStringLiteral("Films/broken.mkv"))});
        QCOMPARE(titles(), QStringList{QStringLiteral("Dawn")});
        QCOMPARE(m_store->videos().size(), 1);
        const VideoItem video = m_store->videos().constFirst();
        QCOMPARE(video.title, QStringLiteral("Scarlet Bond 1080p"));
        QCOMPARE(video.codec, QStringLiteral("hevc"));
        QCOMPARE(video.width, 1920);
        QCOMPARE(video.durationMs, 60'000);
        QCOMPARE(video.artworkKey, QStringLiteral("picture"));
        QCOMPARE(scanAll().added, 0);

        // Renaming keeps what is known about it.
        IUserStore &user = m_database->user();
        user.saveVideoPosition(video.path, 20'000, false);
        QVERIFY(QFile::rename(video.path, path(QStringLiteral("Films/Renamed film.mkv"))));
        scanAll();
        QCOMPARE(m_store->videos().size(), 1);
        VideoItem moved = m_store->videos().constFirst();
        QCOMPARE(moved.id, video.id);
        QCOMPARE(moved.title, QStringLiteral("Renamed film"));
        QCOMPARE(moved.positionMs, 20'000);
        QVERIFY(moved.lastWatchedMs > 0);

        // A copy is not a second video.
        write(QStringLiteral("Backup/copy.mkv"), QStringLiteral("video 1"));
        scanAll();
        QCOMPARE(m_store->videos().size(), 1);

        user.saveVideoPosition(moved.path, 55'000, true);
        QCOMPARE(user.videoProgress(moved.path).positionMs, 0);
        QVERIFY(user.videoProgress(moved.path).watched);
        user.saveVideoPosition(moved.path, 15'000, false); // Watching again.
        QCOMPARE(user.videoProgress(moved.path).positionMs, 15'000);
        QVERIFY(user.videoProgress(moved.path).watched);
        user.setWatched(moved.id, false);
        moved = m_store->videos().constFirst();
        QVERIFY(!moved.watched);
        QCOMPARE(moved.positionMs, 0);

        // The same place, but now with music in it.
        QVERIFY(QFile::remove(path(QStringLiteral("Backup/copy.mkv"))));
        write(QStringLiteral("Films/Renamed film.mkv"), QStringLiteral("Dusk|Shuna|Mix|||2"));
        scanAll();
        QVERIFY(m_store->videos().isEmpty());
        QCOMPARE(titles().size(), 2);
    }

    void importsAndGroups()
    {
        write(QStringLiteral("a/1.flac"), QStringLiteral("Awakening|Rimuru|Resonance|Jura|OST|1"));
        write(QStringLiteral("a/2.flac"), QStringLiteral("Great Sage|Rimuru&Ciel|Resonance|Jura|OST|2"));
        write(QStringLiteral("a/cover.jpg"), QStringLiteral("cover-a"));
        write(QStringLiteral("b/1.mp3"), QStringLiteral("Dawn|Shion|Mix||OST&Lo-Fi|1"));
        write(QStringLiteral("b/CD 2/1.mp3"), QStringLiteral("Dusk|Shuna|Mix|||2"));
        write(QStringLiteral("notes.txt"), QStringLiteral("not music"));
        const ScanResult result = scan();
        QCOMPARE(result.added, 4);
        QVERIFY(result.unreadableFiles.isEmpty());

        const QList<GroupItem> albums = m_store->groups(GroupKind::Album, {});
        QCOMPARE(albums.size(), 2);
        QCOMPARE(albums[0].title, QStringLiteral("Mix")); // Two artists, no album artist, one folder.
        QVERIFY(albums[0].variousArtists);
        QCOMPARE(albums[0].trackCount, 2);
        QCOMPARE(albums[1].subtitle, QStringLiteral("Jura"));
        QCOMPARE(albums[1].artworkKey, QStringLiteral("cover-a"));
        QCOMPARE(albums[1].durationMs, 2000);
        QCOMPARE(m_store->groups(GroupKind::Artist, {}).size(), 4);
        QCOMPARE(m_store->groups(GroupKind::Genre, {}).size(), 2);

        QCOMPARE(titles({}, GroupRef{GroupKind::Album, albums[1].id}),
                 (QStringList{QStringLiteral("Awakening"), QStringLiteral("Great Sage")}));
        for (const GroupItem &artist : m_store->groups(GroupKind::Artist, {})) {
            if (artist.title == u"Ciel")
                QCOMPARE(titles({}, GroupRef{GroupKind::Artist, artist.id}), QStringList{QStringLiteral("Great Sage")});
        }
        QCOMPARE(m_store->tracks({}).constFirst().artist, QStringLiteral("Rimuru"));

        const QList<FormatCount> formats = m_store->formats();
        QCOMPARE(formats.size(), 2);
        QCOMPARE(formats[0].trackCount, 2);
    }

    void skipsUnchangedFiles()
    {
        write(QStringLiteral("1.flac"), QStringLiteral("A|x|y|||1"));
        scan();
        m_files.filesRead = 0;
        QVERIFY(!scan().changedLibrary());
        QCOMPARE(m_files.filesRead, 0);
    }

    void keepsIdentityOfMovedFiles()
    {
        write(QStringLiteral("old/1.flac"), QStringLiteral("A|x|y|||1"));
        scan();
        const QString id = idOf(QStringLiteral("A"));
        QVERIFY(QDir().mkpath(path(QStringLiteral("new"))));
        QVERIFY(QFile::rename(path(QStringLiteral("old/1.flac")), path(QStringLiteral("new/renamed.flac"))));
        const ScanResult result = scan();
        QCOMPARE(result.updated, 1);
        QCOMPARE(result.added, 0);
        QCOMPARE(idOf(QStringLiteral("A")), id);
        QCOMPARE(m_store->tracks({}).constFirst().path, path(QStringLiteral("new/renamed.flac")));
    }

    void keepsIdentityOfSwappedFiles()
    {
        write(QStringLiteral("1.flac"), QStringLiteral("A|x|y|||1"));
        write(QStringLiteral("2.flac"), QStringLiteral("Long B|x|y|||2"));
        scan();
        const QString a = idOf(QStringLiteral("A"));
        const QString b = idOf(QStringLiteral("Long B"));
        QVERIFY(QFile::rename(path(QStringLiteral("1.flac")), path(QStringLiteral("t"))));
        QVERIFY(QFile::rename(path(QStringLiteral("2.flac")), path(QStringLiteral("1.flac"))));
        QVERIFY(QFile::rename(path(QStringLiteral("t")), path(QStringLiteral("2.flac"))));
        scan();
        QCOMPARE(m_store->tracks({}).size(), 2);
        QCOMPARE(idOf(QStringLiteral("A")), a);
        QCOMPARE(idOf(QStringLiteral("Long B")), b);
    }

    void keepsIdentityOfRetaggedFiles()
    {
        write(QStringLiteral("1.flac"), QStringLiteral("A|x|y|||1"));
        scan();
        const QString id = idOf(QStringLiteral("A"));
        // An old copy elsewhere must not take over the edited original.
        QVERIFY(QFile::copy(path(QStringLiteral("1.flac")), path(QStringLiteral("0 backup.flac"))));
        write(QStringLiteral("1.flac"), QStringLiteral("A better title|x|y|||1"));
        scan();
        QCOMPARE(idOf(QStringLiteral("A better title")), id);
        QCOMPARE(titles({.text = QStringLiteral("better")}), QStringList{QStringLiteral("A better title")});
        QCOMPARE(m_store->tracks({}).size(), 2);
    }

    void matchesMovedAndRetaggedFilesOnlyWhenCertain()
    {
        write(QStringLiteral("1.flac"), QStringLiteral("A|x|y||OST|1"));
        scan();
        const QString id = idOf(QStringLiteral("A"));
        QVERIFY(QFile::remove(path(QStringLiteral("1.flac"))));
        write(QStringLiteral("sub/1.flac"), QStringLiteral("A|x|y||Soundtrack|1"));
        scan();
        QCOMPARE(idOf(QStringLiteral("A")), id);

        // Two lost files could both be the origin: create a new track instead.
        write(QStringLiteral("2.flac"), QStringLiteral("A|x|y||Other|1"));
        scan();
        QVERIFY(QFile::remove(path(QStringLiteral("sub/1.flac"))));
        QVERIFY(QFile::remove(path(QStringLiteral("2.flac"))));
        scan();
        write(QStringLiteral("3.flac"), QStringLiteral("A|x|y||Third|1"));
        QCOMPARE(scan().added, 1);
        QVERIFY(idOf(QStringLiteral("A")) != id);
    }

    void listsCopiesOnce()
    {
        write(QStringLiteral("1.flac"), QStringLiteral("A|x|y|||1"));
        scan();
        QVERIFY(QFile::copy(path(QStringLiteral("1.flac")), path(QStringLiteral("copy.flac"))));
        QCOMPARE(scan().added, 1);
        QCOMPARE(m_store->tracks({}).size(), 1);
        QVERIFY(QFile::remove(path(QStringLiteral("1.flac"))));
        scan();
        QCOMPARE(m_store->tracks({}).constFirst().path, path(QStringLiteral("copy.flac")));
    }

    void playlistFoldersKeepCopies()
    {
        for (const char *name : {"Mix A/s.mp3", "Mix B/s.mp3"})
            write(QString::fromLatin1(name), QStringLiteral("Shared|X|One|X||1"));
        write(QStringLiteral("Mix A/a.mp3"), QStringLiteral("Only A|X|Two|X||1"));
        write(QStringLiteral("Mix B/b.mp3"), QStringLiteral("Only B|X|Three|X||1"));
        scan();
        QCOMPARE(titles().size(), 3);
        const QList<FolderPlaylist> found = findFolderPlaylists(trackFiles(*m_store), [](const QString &) { return true; });
        QCOMPARE(found.size(), 2);
        for (const FolderPlaylist &folder : found) {
            QCOMPARE(folder.tracks.size(), 2);
            QCOMPARE(folder.tracks.at(1).title, QStringLiteral("Shared"));
            QVERIFY(folder.tracks.at(1).path.contains(folder.playlist.name));
        }
    }

    void hidesAndRestoresLostFiles()
    {
        write(QStringLiteral("1.flac"), QStringLiteral("A|x|y|||1"));
        scan();
        const QString id = idOf(QStringLiteral("A"));
        QVERIFY(QFile::rename(path(QStringLiteral("1.flac")), m_dir->filePath(QStringLiteral("aside"))));
        QCOMPARE(scan().removed, 1);
        QVERIFY(m_store->tracks({}).isEmpty());
        QVERIFY(m_store->groups(GroupKind::Album, {}).isEmpty());
        QVERIFY(QFile::rename(m_dir->filePath(QStringLiteral("aside")), path(QStringLiteral("1.flac"))));
        scan();
        QCOMPARE(idOf(QStringLiteral("A")), id);
    }

    void keepsTracksOfUnavailableFolders()
    {
        write(QStringLiteral("1.flac"), QStringLiteral("A|x|y|||1"));
        scan();
        QVERIFY(QDir().rename(path({}), m_dir->filePath(QStringLiteral("Unplugged"))));
        const ScanResult result = scan();
        QCOMPARE(result.unavailableFolders.size(), 1);
        QCOMPARE(m_store->tracks({}).size(), 1);
    }

    void retriesUnreadableFiles()
    {
        write(QStringLiteral("1.flac"), QStringLiteral("broken"));
        QCOMPARE(scan().unreadableFiles.size(), 1);
        QVERIFY(m_store->tracks({}).isEmpty());
        write(QStringLiteral("1.flac"), QStringLiteral("A|x|y|||1"));
        QCOMPARE(scan().added, 1);
    }

    void stopsWhenAsked()
    {
        for (int i = 0; i < 10; ++i)
            write(QStringLiteral("%1.flac").arg(i), QStringLiteral("T%1|x|y|||1").arg(i));
        std::stop_source stop;
        const ScanResult result = LibraryScanner(*m_store, m_files).scan(stop.get_token(), [&](int done, int total) {
            QCOMPARE(total, 10);
            if (done == 3)
                stop.request_stop();
        });
        QVERIFY(result.cancelled);
        QCOMPARE(m_store->tracks({}).size(), 3);
        QCOMPARE(scan().added, 7);
    }

    void managesFolders()
    {
        write(QStringLiteral("in/1.flac"), QStringLiteral("A|x|y|||1"));
        scan();
        const QString id = idOf(QStringLiteral("A"));
        const LibraryFolder outer = m_store->folders().constFirst();
        QCOMPARE(m_store->addFolder(path(QStringLiteral("in"))).id, outer.id); // Already covered.
        m_store->removeFolder(outer.id);
        QVERIFY(m_store->tracks({}).isEmpty());

        m_store->addFolder(path(QStringLiteral("in")));
        scan();
        QCOMPARE(idOf(QStringLiteral("A")), id);
        m_store->addFolder(path({})); // Replaces the inner folder.
        QCOMPARE(m_store->folders().size(), 1);
        QCOMPARE(m_store->tracks({}).size(), 1);
    }

    void searches_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<int>("found");
        QTest::newRow("everything") << "" << 3;
        QTest::newRow("middle of word") << "wakeni" << 1;
        QTest::newRow("case") << "GREAT sage" << 1;
        QTest::newRow("word order and fields") << "resonance rimuru" << 2;
        QTest::newRow("genre") << "soundtrack" << 2;
        QTest::newRow("one character") << QStringLiteral("賢") << 1;
        QTest::newRow("three characters") << QStringLiteral("大賢者") << 1;
        QTest::newRow("full width") << QStringLiteral("ＧＲＥＡＴ") << 1;
        QTest::newRow("short and long") << QStringLiteral("賢 resonance") << 1;
        QTest::newRow("quotes") << "\"great" << 0;
        QTest::newRow("wildcard") << "%" << 0;
        QTest::newRow("operators") << "NOT AND" << 0;
        QTest::newRow("nothing") << "xyz" << 0;
    }

    void searches()
    {
        QFETCH(QString, text);
        write(QStringLiteral("1.flac"), QStringLiteral("Awakening|Rimuru|Resonance||Soundtrack|1"));
        write(QStringLiteral("2.flac"), QStringLiteral("大賢者 Great Sage|Rimuru|Resonance||Soundtrack|2"));
        write(QStringLiteral("3.mp3"), QStringLiteral("Dawn|Shion|Mix||Lo-Fi|1"));
        scan();
        QTEST(int(m_store->tracks({.text = text}).size()), "found");
        QCOMPARE(m_store->groups(GroupKind::Album, {.text = QStringLiteral("sage")}).constFirst().trackCount, 2);
        QCOMPARE(m_store->groups(GroupKind::Album, {.codec = QStringLiteral("MP3")}).size(), 1);
    }

    void staysFastWithManyTracks()
    {
#ifdef QT_NO_DEBUG
        constexpr int tracks = 50'000;
        constexpr qint64 limit = 100; // Fast enough to search while typing.
#else
        constexpr int tracks = 5'000;
        constexpr qint64 limit = 500;
#endif
        QElapsedTimer timer;
        timer.start();
        m_store->transaction([&] {
            for (int i = 0; i < tracks; ++i) {
                TrackMetadata track;
                track.title = QStringLiteral("Song number %1 歌%2").arg(i).arg(i % 97);
                track.artists = {QStringLiteral("Artist %1").arg(i / 12 % 1000)};
                track.album = QStringLiteral("Album %1").arg(i / 12);
                track.albumArtist = track.artists.constFirst();
                track.genres = {QStringLiteral("Genre %1").arg(i % 40)};
                track.codec = i % 3 ? QStringLiteral("FLAC") : QStringLiteral("MP3");
                track.durationMs = 200'000;
                m_store->saveTrack({path(QStringLiteral("%1.flac").arg(i)), i + 1, 1}, QByteArray::number(i), track,
                                   QStringLiteral("cover%1").arg(i / 12), {});
            }
        });
        qInfo("Import: %lld ms", timer.restart());
        const auto measure = [&](const char *name, const auto &query) {
            timer.restart();
            const auto count = query().size();
            qInfo("%s: %lld ms, %lld rows", name, timer.elapsed(), qint64(count));
            return timer.elapsed();
        };
        QVERIFY(measure("Search, long word", [&] { return m_store->tracks({.text = QStringLiteral("number 4242")}); }) < limit);
        QVERIFY(measure("Search, one character", [&] { return m_store->tracks({.text = QStringLiteral("歌42")}); }) < limit);
        QVERIFY(measure("Search albums", [&] { return m_store->groups(GroupKind::Album, {.text = QStringLiteral("number 4242")}); }) < limit);
        measure("All tracks", [&] { return m_store->tracks({}); });
        measure("All albums", [&] { return m_store->groups(GroupKind::Album, {}); });
        measure("All artists", [&] { return m_store->groups(GroupKind::Artist, {}); });
        measure("All genres", [&] { return m_store->groups(GroupKind::Genre, {}); });
    }
};

QTEST_GUILESS_MAIN(TestLibrary)
#include "tst_library.moc"
