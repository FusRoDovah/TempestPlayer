#include "FileLogger.h"
#include "Redaction.h"

#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>

#include <memory>
#include <vector>

using namespace tempest;

class TestLogging : public QObject {
    Q_OBJECT

    static QByteArray readAll(const QString &path)
    {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }

private slots:
    void cleanup() { FileLogger::uninstall(); }

    void writesJsonLines()
    {
        QTemporaryDir dir;
        QVERIFY(FileLogger::install({.directory = dir.filePath(QStringLiteral("logs"))}));
        qWarning("Title: %s", "転生\n\"quoted\"");
        FileLogger::uninstall();

        const QByteArray log = readAll(dir.filePath(QStringLiteral("logs/tempest.log")));
        QCOMPARE(log.count('\n'), 1);
        const QJsonObject entry = QJsonDocument::fromJson(log).object();
        QCOMPARE(entry.value(u"level").toString(), QStringLiteral("warning"));
        QCOMPARE(entry.value(u"message").toString(), QStringLiteral("Title: 転生\n\"quoted\""));
    }

    void rotatesAndLimitsFiles()
    {
        QTemporaryDir dir;
        QVERIFY(FileLogger::install({.directory = dir.path(), .maxFileBytes = 1000, .maxFiles = 3}));
        for (int i = 0; i < 100; ++i)
            qInfo("message %d", i);
        FileLogger::uninstall();

        const QFileInfoList files = QDir(dir.path()).entryInfoList(QDir::Files);
        QCOMPARE(files.size(), 3);
        for (const QFileInfo &file : files)
            QVERIFY(file.size() <= 1000);
        QVERIFY(readAll(dir.filePath(QStringLiteral("tempest.log"))).contains("message 99"));
    }

    void acceptsMessagesFromManyThreads()
    {
        QTemporaryDir dir;
        QVERIFY(FileLogger::install({.directory = dir.path()}));
        std::vector<std::unique_ptr<QThread>> threads;
        for (int t = 0; t < 4; ++t) {
            threads.emplace_back(QThread::create([] {
                for (int i = 0; i < 50; ++i)
                    qInfo("x");
            }));
            threads.back()->start();
        }
        for (const auto &thread : threads)
            QVERIFY(thread->wait(10000));
        FileLogger::uninstall();
        QCOMPARE(readAll(dir.filePath(QStringLiteral("tempest.log"))).count('\n'), 200);
    }

    void secretsNeverReachTheFile()
    {
        QTemporaryDir dir;
        QVERIFY(FileLogger::install({.directory = dir.path()}));
        qInfo("Authorization: Bearer SECRET1.abc");
        qInfo("POST grant_type=refresh&refresh_token=SECRET2&x=1");
        qInfo("{\"access_token\": \"SECRET3\", \"expires_in\": 3600}");
        qInfo("GET /callback?code=SECRET4&state=ok");
        qInfo("api_sig=SECRET5 sk=SECRET6");
        FileLogger::uninstall();

        const QByteArray log = readAll(dir.filePath(QStringLiteral("tempest.log")));
        QCOMPARE(log.count("[redacted]"), 6);
        QVERIFY2(!log.contains("SECRET"), log.constData());
        QVERIFY(log.contains("expires_in"));
    }

    void ordinaryTextIsUnchanged()
    {
        const QString text = QStringLiteral("HTTP error code: 403 for track 'Tokens of Love'");
        QCOMPARE(redactSecrets(text), text);
    }

    void reportsUnusableDirectory()
    {
        QTemporaryDir dir;
        QFile blocker(dir.filePath(QStringLiteral("blocked")));
        QVERIFY(blocker.open(QIODevice::WriteOnly));
        QVERIFY(!FileLogger::install({.directory = blocker.fileName()}));
    }
};

QTEST_GUILESS_MAIN(TestLogging)
#include "tst_logging.moc"
