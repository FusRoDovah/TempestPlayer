#include "Controllers/PlaybackController.h"
#include "Controllers/StreamController.h"
#include "JsonSettingsStore.h"
#include "MpvPlaybackEngine.h"
#include "Services/PlaybackSwitch.h"
#include "Support/FakePlaybackEngine.h"

#include <QElapsedTimer>
#include <QFile>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>
#include <QThread>

using namespace tempest;

class TestStream : public QObject {
    Q_OBJECT

    QTcpServer m_server;
    int m_answers = 0;

    QString address(const char *path) const
    {
        return QStringLiteral("http://localhost:%1/%2").arg(m_server.serverPort()).arg(QLatin1String(path));
    }

private slots:
    void initTestCase()
    {
        connect(&m_server, &QTcpServer::newConnection, this, [this] {
            QTcpSocket *socket = m_server.nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, socket, [this, socket] {
                const QByteArray path = socket->readAll().split(' ').value(1);
                QByteArray status = "200 OK";
                QByteArray body = "<!doctype html><html><body>Hello</body></html>";
                QByteArray headers = "Content-Type: text/html\r\n";
                if (path.startsWith("/secret")) {
                    status = "403 Forbidden";
                } else if (path.startsWith("/radio")) {
                    QFile file(QStringLiteral(TEMPEST_FIXTURES "/Music/sample.mp3"));
                    if (file.open(QIODevice::ReadOnly))
                        body = file.readAll();
                    headers = "Content-Type: audio/mpeg\r\n";
                }
                socket->write("HTTP/1.1 " + status + "\r\n" + headers + "Connection: close\r\nContent-Length: "
                              + QByteArray::number(body.size()) + "\r\n\r\n" + body);
                socket->flush();
                socket->disconnectFromHost();
                ++m_answers;
            });
        });
        QVERIFY(m_server.listen(QHostAddress::LocalHost));
    }

    void recognizesAddresses()
    {
        const auto read = [](const char *text) {
            const std::optional<QUrl> url = StreamController::addressFrom(QString::fromUtf8(text));
            return url ? url->toString() : QString();
        };
        QCOMPARE(read(" https://example.com/a.m3u8?key=1 "), QStringLiteral("https://example.com/a.m3u8?key=1"));
        QCOMPARE(read("youtu.be/aqz-KE-bpKQ"), QStringLiteral("https://youtu.be/aqz-KE-bpKQ"));
        QCOMPARE(read("rtsp://192.168.0.2:554/cam"), QStringLiteral("rtsp://192.168.0.2:554/cam"));
        QCOMPARE(read("hello"), QString());
        QCOMPARE(read("two words.com"), QString());
        QCOMPARE(read("C:\\Music\\a.mp3"), QString());
        QCOMPARE(read("file://server/a.mp3"), QString());
        QCOMPARE(read("javascript://example.com/"), QString());
        QCOMPARE(read(""), QString());
    }

    void playsAndExplainsFailures()
    {
        MpvPlaybackEngine engine(createMpv(MpvMode::Headless));
        JsonSettingsStore settings{QString()};
        PlaybackController player(engine, settings);
        StreamController streams(engine, player);
        connect(&streams, &StreamController::openRequested, &player, [&](const QUrl &url) { player.open(url); });
        streams.setWatching(true);

        QStringList log;
        static QStringList *messages = nullptr;
        messages = &log;
        const QtMessageHandler old = qInstallMessageHandler(
            [](QtMsgType, const QMessageLogContext &, const QString &text) { messages->append(text); });
        QVERIFY(streams.open(address("secret?token=hush")));
        [&] { QTRY_VERIFY(!player.errorText().isEmpty()); }();
        qInstallMessageHandler(old);
        QVERIFY2(player.errorText().contains(u"403"), qPrintable(player.errorText()));
        QCOMPARE(streams.failedAddress(), address("secret"));
        QVERIFY(!streams.isActive());
        QVERIFY2(!log.join(u'\n').contains(u"hush"), qPrintable(log.join(u'\n')));

        // Also when everything arrives at once, as in a busy application.
        QVERIFY(streams.open(address("secret")));
        const int answers = m_answers;
        QElapsedTimer timer;
        timer.start();
        while (m_answers == answers && timer.elapsed() < 5000)
            QCoreApplication::processEvents();
        QThread::msleep(300);
        QTRY_VERIFY(!player.errorText().isEmpty());
        QVERIFY2(player.errorText().contains(u"403"), qPrintable(player.errorText()));

        QVERIFY(streams.open(address("page.html")));
        QTRY_COMPARE(player.errorText(), QStringLiteral("This address leads to a web page or to an unsupported format."));
        QCOMPARE(streams.failedAddress(), address("page.html"));

        QVERIFY(streams.open(address("radio")));
        QTRY_COMPARE(player.state(), PlaybackState::Playing);
        QVERIFY(streams.isActive());
        QTRY_VERIFY(player.title() != u"radio"); // The title from its tags.
        QTRY_VERIFY(streams.details().at(1).toMap().value(QStringLiteral("value")).toString().startsWith(u"MP3"));
        QCOMPARE(streams.failedAddress(), address("page.html")); // Another one failed.
        player.stop();
        QVERIFY(!streams.isActive());
    }

    void switchesBetweenEngines()
    {
        FakePlaybackEngine main;
        FakePlaybackEngine special;
        PlaybackSwitch engine(main, special, &StreamController::isYouTube);
        QList<PlaybackState> states;
        connect(&engine, &IPlaybackEngine::stateChanged, this, [&](PlaybackState state) { states << state; });
        const QUrl file = QUrl::fromLocalFile(QStringLiteral(TEMPEST_FIXTURES "/Music/sample.mp3"));
        engine.setVolume(0.3);
        QCOMPARE(special.volume(), 0.3);
        engine.load(file);
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);
        engine.load(QUrl(QStringLiteral("https://youtu.be/aqz-KE-bpKQ")));
        QCOMPARE(main.state(), PlaybackState::Stopped);
        QTRY_COMPARE(engine.state(), PlaybackState::Failed); // The fake only plays files.
        QCOMPARE(states, (QList{PlaybackState::Loading, PlaybackState::Playing, PlaybackState::Stopped,
                                PlaybackState::Loading, PlaybackState::Failed}));
        states.clear();
        main.load(file); // Nobody asked for it.
        QTRY_COMPARE(main.state(), PlaybackState::Playing);
        QVERIFY(states.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestStream)
#include "tst_stream.moc"
