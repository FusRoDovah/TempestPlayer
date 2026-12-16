#include "Support/TestLibraryServices.h"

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

    void reportsDatabaseErrors()
    {
        TestLibraryServices services;
        StoreRunner broken([]() -> std::unique_ptr<IStore> { throw std::runtime_error("disk full"); });
        LibraryController library({.runner = broken, .files = services.files, .watcher = services.watcher, .artworkUrl = {}});
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral("Music library error: disk full")));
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
