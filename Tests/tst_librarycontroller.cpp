#include "Controllers/TagController.h"
#include "Support/TestLibraryServices.h"
#include "TagWriter.h"

#include <QAbstractItemModelTester>
#include <QDir>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTest>

using namespace tempest;

class TestLibraryController : public QObject {
    Q_OBJECT

    static QString fixture(const QString &name) { return QStringLiteral(TEMPEST_FIXTURES "/Music/") + name; }

private slots:
    void listsSearchesAndPlays()
    {
        TestLibraryServices services;
        LibraryController library(services.services());
        QAbstractItemModelTester groupsTester(library.groups());
        QAbstractItemModelTester tracksTester(library.tracks());
        QTRY_VERIFY(library.isReady());
        QVERIFY(library.folders().isEmpty());
        QVERIFY(library.selection().isEmpty());

        const QString music = services.dir.filePath(QStringLiteral("Musik ♪"));
        QVERIFY(QDir().mkpath(music));
        QVERIFY(QFile::copy(fixture(QStringLiteral("sample.flac")), music + QStringLiteral("/1.flac")));
        QVERIFY(QFile::copy(fixture(QStringLiteral("sample.aac")), music + QStringLiteral("/untagged.aac")));
        library.addFolder(QUrl::fromLocalFile(music));
        QTRY_COMPARE(library.trackTotal(), 2);
        QCOMPARE(services.watcher.folders, QStringList{music});

        QTRY_COMPARE(library.groups()->rowCount(), 1); // One has no album.
        QTRY_COMPARE(library.selection().value(QStringLiteral("quality")).toString(), QStringLiteral("FLAC 24-bit · 48 kHz"));
        QCOMPARE(library.selection().value(QStringLiteral("subtitle")).toString(), QStringLiteral("Jura Orchestra"));
        const QUrl cover = library.artworkUrl(library.selection().value(QStringLiteral("artworkKey")).toString());
        QVERIFY(QFile::exists(cover.toLocalFile()));

        QSignalSpy play(&library, &LibraryController::playRequested);
        library.play(5); // No such row.
        library.play(0);
        QCOMPARE(play.size(), 1);

        library.setView(LibraryController::Tracks);
        QTRY_COMPARE(library.tracks()->rowCount(), 2);
        library.setSearchText(QStringLiteral("賢者"));
        QTRY_COMPARE(library.tracks()->rowCount(), 1);
        library.setSearchText({});
        library.setFormat(QStringLiteral("AAC"));
        QTRY_COMPARE(library.tracks()->data(library.tracks()->index(0, 0),
                         library.tracks()->roleNames().key("title")).toString(), QStringLiteral("untagged"));

        // The library is still there after a restart.
        LibraryController restarted(services.services());
        QTRY_COMPARE(restarted.trackTotal(), 2);
        QCOMPARE(restarted.folders().size(), 1);

        library.removeFolder(library.folders().constFirst().toMap().value(QStringLiteral("id")).toString());
        QTRY_COMPARE(library.tracks()->rowCount(), 0);
        QVERIFY(QFile::exists(music + QStringLiteral("/1.flac")));
    }

    void noticesNewFiles()
    {
        TestLibraryServices services;
        LibraryController library(services.services());
        const QString music = services.dir.filePath(QStringLiteral("Music"));
        QVERIFY(QDir().mkpath(music));
        library.addFolder(QUrl::fromLocalFile(music));
        QTRY_COMPARE(library.folders().size(), 1);
        QTRY_VERIFY(!library.isScanning());
        QVERIFY(QFile::copy(fixture(QStringLiteral("sample.mp3")), music + QStringLiteral("/new.mp3")));
        emit services.watcher.changed();
        QTRY_COMPARE_WITH_TIMEOUT(library.trackTotal(), 1, 10'000);
    }

    void editsTags()
    {
        TestLibraryServices services;
        LibraryController library(services.services());
        TagWriter writer;
        TagController tags({.runner = services.runner, .files = services.files, .writer = writer, .artworkUrl = services.services().artworkUrl});
        connect(&tags, &TagController::finished, &library, &LibraryController::rescan);
        QSignalSpy loaded(&tags, &TagController::loaded);
        QSignalSpy finished(&tags, &TagController::finished);
        QSignalSpy notice(&tags, &TagController::notice);

        const QString music = services.dir.filePath(QStringLiteral("Music"));
        QVERIFY(QDir().mkpath(music));
        QVERIFY(QFile::copy(fixture(QStringLiteral("sample.flac")), music + QStringLiteral("/1.flac")));
        QVERIFY(QFile::copy(fixture(QStringLiteral("sample.aac")), music + QStringLiteral("/untagged.aac")));
        library.setView(LibraryController::Tracks);
        library.addFolder(QUrl::fromLocalFile(music));
        QTRY_COMPARE(library.tracks()->rowCount(), 2);
        QTRY_VERIFY(!library.isScanning());
        QStringList ids = library.trackIds();
        ids.sort();

        tags.edit(ids);
        QTRY_COMPARE(loaded.size(), 1);
        QCOMPARE(tags.count(), 2);
        QVERIFY(tags.mixed().contains(QStringLiteral("album")));
        QVERIFY(tags.values().value(QStringLiteral("album")).toString().isEmpty());
        QVERIFY(tags.isCoverMixed());

        // Untouched fields stay different; an empty one was not touched.
        tags.save({{QStringLiteral("album"), QString()}, {QStringLiteral("artists"), QStringLiteral(" A;B ; a")}});
        QVERIFY(tags.isSaving());
        QTRY_COMPARE(finished.size(), 1);
        QCOMPARE(tags.savedCount(), 2);
        QCOMPARE(services.files.readMetadata(music + QStringLiteral("/1.flac"))->album, QStringLiteral("Tempest Resonance"));
        QCOMPARE(services.files.readMetadata(music + QStringLiteral("/untagged.aac"))->artists, (QStringList{QStringLiteral("A"), QStringLiteral("B")}));
        const int artist = library.tracks()->roleNames().key("artist");
        QTRY_COMPARE(library.tracks()->index(0, 0).data(artist).toString(), QStringLiteral("A, B"));
        QTRY_VERIFY(!library.isScanning());
        QStringList after = library.trackIds();
        after.sort();
        QCOMPARE(after, ids); // The same tracks as before.

        // Nothing changed, nothing written.
        tags.edit(ids);
        QTRY_COMPARE(loaded.size(), 2);
        QCOMPARE(tags.values().value(QStringLiteral("artists")).toString(), QStringLiteral("A; B"));
        tags.save(tags.values());
        QCOMPARE(finished.size(), 2);
        QVERIFY(!tags.isSaving());

        tags.chooseCover(QUrl::fromLocalFile(music + QStringLiteral("/1.flac")));
        QVERIFY(!tags.isCoverEdited());
        tags.chooseCover(QUrl::fromLocalFile(QStringLiteral(TEMPEST_FIXTURES "/cover.png")));
        QVERIFY(tags.isCoverEdited());
        tags.save({});
        QTRY_COMPARE(finished.size(), 3);
        QVERIFY(!services.files.readMetadata(music + QStringLiteral("/untagged.aac"))->artwork.isEmpty());
        QCOMPARE(notice.size(), 3);
    }

    void reportsDatabaseErrors()
    {
        TestLibraryServices services;
        StoreRunner broken([]() -> std::unique_ptr<IStore> { throw std::runtime_error("disk full"); });
        LibraryController library({.runner = broken, .files = services.files, .watcher = services.watcher, .artworkUrl = {}});
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral("Library error: disk full")));
        QTRY_VERIFY(library.errorText().contains(QStringLiteral("disk full")));
    }

    void closesDuringScan()
    {
        TestLibraryServices services;
        const QString music = services.dir.filePath(QStringLiteral("Music"));
        QVERIFY(QDir().mkpath(music));
        for (int i = 0; i < 100; ++i)
            QVERIFY(QFile::copy(fixture(QStringLiteral("sample.ogg")), QStringLiteral("%1/%2.ogg").arg(music).arg(i)));
        auto library = std::make_unique<LibraryController>(services.services());
        library->addFolder(QUrl::fromLocalFile(music));
        QTRY_VERIFY(library->isScanning());
        library.reset();
    }
};

QTEST_GUILESS_MAIN(TestLibraryController)
#include "tst_librarycontroller.moc"
