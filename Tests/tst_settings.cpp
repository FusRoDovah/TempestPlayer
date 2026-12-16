#include "JsonSettingsStore.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using tempest::JsonSettingsStore;
using Status = JsonSettingsStore::LoadStatus;

class TestSettings : public QObject {
    Q_OBJECT

private slots:
    void savesAndLoads()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("new folder/settings.json"));
        JsonSettingsStore store(path);
        QCOMPARE(store.load(), Status::NoFile);
        store.setValue(QStringLiteral("playback.volume"), 0.5);
        store.setValue(QStringLiteral("old"), true);
        store.remove(QStringLiteral("old"));
        QVERIFY(store.save());

        JsonSettingsStore reloaded(path);
        QCOMPARE(reloaded.load(), Status::Loaded);
        QCOMPARE(reloaded.value(QStringLiteral("playback.volume")).toDouble(), 0.5);
        QCOMPARE(reloaded.value(QStringLiteral("old"), 7).toInt(), 7);
    }

    void recoversFromBadFiles_data()
    {
        QTest::addColumn<QByteArray>("content");
        QTest::newRow("empty") << QByteArray();
        QTest::newRow("cut off") << QByteArray(R"({"version":1,"values":{"a")");
        QTest::newRow("newer format") << QByteArray(R"({"version":99,"values":{}})");
    }

    void recoversFromBadFiles()
    {
        QFETCH(QByteArray, content);
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("settings.json"));
        {
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write(content);
        }

        JsonSettingsStore store(path);
        QCOMPARE(store.load(), Status::Recovered);
        QFile kept(path + QStringLiteral(".bad"));
        QVERIFY(kept.open(QIODevice::ReadOnly));
        QCOMPARE(kept.readAll(), content);

        store.setValue(QStringLiteral("a"), 1);
        QVERIFY(store.save());
        QCOMPARE(store.load(), Status::Loaded);
    }
};

QTEST_GUILESS_MAIN(TestSettings)
#include "tst_settings.moc"
