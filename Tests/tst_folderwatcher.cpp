#include "WindowsFolderWatcher.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace tempest;

class TestFolderWatcher : public QObject {
    Q_OBJECT
private slots:
    void reportsChangesInSubfolders()
    {
        QTemporaryDir dir;
        const QString sub = dir.filePath(QStringLiteral("音楽/Album"));
        QVERIFY(QDir().mkpath(sub));
        WindowsFolderWatcher watcher;
        QSignalSpy changed(&watcher, &IFolderWatcher::changed);
        watcher.watch({dir.path(), dir.filePath(QStringLiteral("does not exist"))});

        for (int i = 0; i < 2; ++i) { // It has to keep working after the first change.
            changed.clear();
            QFile file(QStringLiteral("%1/%2.mp3").arg(sub).arg(i));
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.close();
            QTRY_VERIFY(!changed.isEmpty());
            QTest::qWait(100);
        }

        watcher.watch({});
        changed.clear();
        QVERIFY(QFile::remove(sub + QStringLiteral("/0.mp3")));
        QTest::qWait(200);
        QVERIFY(changed.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestFolderWatcher)
#include "tst_folderwatcher.moc"
