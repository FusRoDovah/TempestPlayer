#include "Controllers/VideoController.h"
#include "Controllers/WatchSyncController.h"
#include "JsonSettingsStore.h"
#include "Services/StoreRunner.h"
#include "SqliteStore.h"
#include "Support/WaitForWrites.h"
#include "TempestWatchFolder.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>

using namespace tempest;

namespace {

const QString kFirst = QStringLiteral("C:/v/Show S01E01.mkv");
const QString kSecond = QStringLiteral("C:/v/Show S01E02.mkv");
const QString kThird = QStringLiteral("C:/v/Show S01E03.mkv");
const QString kFilm = QStringLiteral("C:/v/Film (2001).mkv");
const QString kOther = QStringLiteral("C:/v/holiday.mkv");

QJsonObject readJson(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

void writeJson(const QString &path, const QJsonObject &content)
{
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(QJsonDocument(content).toJson());
}

} // namespace

class TestWatchSync : public QObject {
    Q_OBJECT
private slots:
    void syncsWithTempestWatch()
    {
        QTemporaryDir dir;
        const QDir watch(dir.filePath(QStringLiteral("watch")));
        QDir().mkpath(watch.path());
        TempestWatchFolder folder(watch.path());
        QVERIFY(!folder.isInstalled());
        QVERIFY(QFile(watch.filePath(QStringLiteral("library.db"))).open(QIODevice::WriteOnly));
        QVERIFY(folder.isInstalled());
        const QDir link(watch.filePath(QStringLiteral("TempestPlayer")));
        const QDir notes(link.filePath(QStringLiteral("notes")));
        // Takes the notes away, as TempestWatch does.
        const auto take = [&] {
            QList<QJsonObject> found;
            for (const QString &name : notes.entryList({QStringLiteral("*.json")}, QDir::Files, QDir::Name)) {
                found.append(readJson(notes.filePath(name)));
                QFile::remove(notes.filePath(name));
            }
            return found;
        };

        StoreRunner runner([path = dir.filePath(QStringLiteral("library.db"))] { return std::make_unique<SqliteStore>(path); });
        runner.write([](IStore &store) {
            for (const QString &path : {kFirst, kSecond, kThird, kFilm, kOther})
                store.library().saveVideo({path, 1, 1}, QFileInfo(path).completeBaseName().toUtf8(), QFileInfo(path).completeBaseName(),
                                          {.durationMs = 1000, .width = 0, .height = 0, .codec = {}, .picture = {}}, {}, {});
            store.user().saveVideoPosition(kFirst, 0, true);
            store.user().saveVideoPosition(kOther, 0, true);
        });
        JsonSettingsStore settings{QString()};
        waitForWrites(runner);
        VideoController videos(runner);
        const auto watched = [&](const QString &path) {
            const auto &all = videos.allVideos();
            const auto found = std::ranges::find(all, path, &VideoItem::path);
            return found != all.cend() && found->watched;
        };
        const auto idOf = [&](const QString &path) { return std::ranges::find(videos.allVideos(), path, &VideoItem::path)->id; };
        QTRY_COMPARE(videos.allVideos().size(), 5);

        {
            WatchSyncController sync(videos, settings, folder);
            QVERIFY(sync.isAvailable());
            QVERIFY(!sync.isEnabled());
            videos.reload();
            QTest::qWait(200);
            QVERIFY(!link.exists()); // Nothing before the user wants it.

            // The first time: what was watched before, without a time.
            sync.setEnabled(true);
            QList<QJsonObject> found = take();
            QCOMPARE(found.size(), 1);
            QVERIFY(!found[0].contains(u"at"));
            QCOMPARE(found[0][u"videos"].toArray().size(), 1); // Not the other video.
            QCOMPARE(QDir::fromNativeSeparators(found[0][u"videos"][0][u"path"].toString()), kFirst);
            QCOMPARE(found[0][u"videos"][0][u"finished"].toBool(), false);
            QCOMPARE(readJson(link.filePath(QStringLiteral("library.json")))[u"videos"].toArray().size(), 5);

            // Marked here: with a time.
            videos.setWatched(idOf(kSecond), true);
            QTRY_COMPARE(notes.entryList({QStringLiteral("*.json")}, QDir::Files).size(), 1);
            found = take();
            QVERIFY(found[0].contains(u"at"));

            // Played to the end: once, also when it is marked afterwards.
            sync.addFinished(kThird);
            sync.addFinished(kOther); // No episode or film.
            videos.setWatched(idOf(kThird), true);
            QTRY_VERIFY(watched(kThird));
            QTest::qWait(200);
            found = take();
            QCOMPARE(found.size(), 1);
            QCOMPARE(found[0][u"videos"][0][u"finished"].toBool(), true);

            // Streamed.
            sync.addStreamed({.series = QStringLiteral("Show (Dub)"), .season = 2, .number = 4, .last = 12});
            sync.addStreamed({.series = QStringLiteral("Show"), .season = 0, .number = 0, .last = 0}); // Unclear.
            found = take();
            QCOMPARE(found.size(), 1);
            QCOMPARE(found[0][u"videos"][0][u"title"].toString(), QStringLiteral("Show"));
            QCOMPARE(found[0][u"videos"][0][u"season"].toInt(), 2);
            QCOMPARE(found[0][u"videos"][0][u"number"].toInt(), 4);

            // What TempestWatch counts as watched is marked here, and not sent back.
            writeJson(link.filePath(QStringLiteral("watched.json")), {{QStringLiteral("format"), 1}, {QStringLiteral("videos"), QJsonArray{kFilm, kFirst}}});
            QTRY_VERIFY(watched(kFilm));
            QTest::qWait(200);
            QVERIFY(take().isEmpty());

            // Taken back here: it stays so, also when TempestWatch says it again.
            videos.setWatched(idOf(kFilm), false);
            QTRY_VERIFY(!watched(kFilm));
            writeJson(link.filePath(QStringLiteral("watched.json")), {{QStringLiteral("format"), 1}, {QStringLiteral("videos"), QJsonArray{kFirst, kFilm}}});
            QTest::qWait(300);
            QVERIFY(!watched(kFilm));
        }

        // After a restart, nothing is told twice.
        {
            WatchSyncController sync(videos, settings, folder);
            QVERIFY(sync.isEnabled());
            videos.reload();
            QTest::qWait(300);
            QVERIFY(take().isEmpty());
            QVERIFY(!watched(kFilm));
            sync.setEnabled(false);
            QVERIFY(!QFile::exists(link.filePath(QStringLiteral("library.json"))));
            sync.addStreamed({.series = QStringLiteral("Show"), .season = 1, .number = 5, .last = 12});
            QVERIFY(take().isEmpty());
        }

        // A damaged answer changes nothing.
        WatchSyncController sync(videos, settings, folder);
        sync.setEnabled(true);
        QFile damaged(link.filePath(QStringLiteral("watched.json")));
        QVERIFY(damaged.open(QIODevice::WriteOnly));
        damaged.write("{");
        damaged.close();
        QCOMPARE(folder.watched(), QStringList());
    }
};

QTEST_MAIN(TestWatchSync)
#include "tst_watchsync.moc"
