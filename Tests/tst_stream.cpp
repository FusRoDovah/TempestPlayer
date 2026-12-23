#include "Controllers/PlaybackController.h"
#include "Controllers/StreamController.h"
#include "JsonSettingsStore.h"
#include "MpvHandle.h"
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

#include <algorithm>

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
    void keepsKeysOutOfTheLog()
    {
        // Debrid links carry the key in the path.
        QCOMPARE(MpvPlaybackEngine::withoutSecrets(QStringLiteral(
                     "Opening https://torrentio.strem.fun/resolve/torbox/KEY123/abc/1/x.mkv failed")),
                 QStringLiteral("Opening https://torrentio.strem.fun/... failed"));
        QCOMPARE(MpvPlaybackEngine::withoutSecrets(QStringLiteral(
                     "'http://user:pw@example.org:8080/a?token=1' and https://b.example/")),
                 QStringLiteral("'http://example.org/...' and https://b.example/..."));
        QCOMPARE(MpvPlaybackEngine::withoutSecrets(QStringLiteral("https://host.example")),
                 QStringLiteral("https://host.example"));
        QCOMPARE(MpvPlaybackEngine::withoutSecrets(QStringLiteral("HTTP error 403 Forbidden")),
                 QStringLiteral("HTTP error 403 Forbidden"));
    }

    void buffersOnlineStreamsAhead()
    {
        const MpvHandle mpv = createMpv(MpvMode::Headless);
        QVERIFY(mpv);
        const auto number = [&](const char *name) {
            char *text = mpv_get_property_string(mpv.get(), name);
            const double value = text ? QByteArray(text).toDouble() : -1;
            mpv_free(text);
            return value;
        };
        QCOMPARE(number("cache-pause-wait"), 3.0);
        QCOMPARE(number("demuxer-max-bytes"), 400.0 * 1024 * 1024);
        QCOMPARE(number("cache-secs"), 300.0);
    }

    void initTestCase()
    {
        connect(&m_server, &QTcpServer::newConnection, this, [this] {
            QTcpSocket *socket = m_server.nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, socket, [this, socket] {
                const QByteArray request = socket->readAll();
                const QByteArray path = request.split(' ').value(1);
                QByteArray status = "200 OK";
                QByteArray body = "<!doctype html><html><body>Hello</body></html>";
                QByteArray headers = "Content-Type: text/html\r\n";
                const bool isGuarded = path.startsWith("/guarded");
                const bool isInvited = request.contains("Referer: https://a.example/?a=1,2\r\n") && request.contains("X-Pass: yes\r\n");
                if (path.startsWith("/extra.srt")) {
                    QFile file(QStringLiteral(TEMPEST_FIXTURES "/Video/extra.srt"));
                    if (file.open(QIODevice::ReadOnly))
                        body = file.readAll();
                } else if (path.startsWith("/silent.png")) {
                    QFile file(QStringLiteral(TEMPEST_FIXTURES "/cover.png"));
                    if (file.open(QIODevice::ReadOnly))
                        body = file.readAll();
                    headers = "Content-Type: image/png\r\n";
                } else if (path.startsWith("/secret") || (isGuarded && !isInvited)) {
                    status = "403 Forbidden";
                } else if (path.startsWith("/radio") || isGuarded) {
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

    void sendsWhatAStreamNeeds()
    {
        MpvPlaybackEngine engine(createMpv(MpvMode::Headless));
        QSignalSpy titles(&engine, &IPlaybackEngine::titleChanged);
        const QUrl source(address("guarded"));
        engine.load(source);
        QTRY_COMPARE(engine.state(), PlaybackState::Failed);

        engine.prepare({.source = source,
                        .title = QStringLiteral("Mine"),
                        .headers = {{QStringLiteral("Referer"), QStringLiteral("https://a.example/?a=1,2")},
                                    {QStringLiteral("X-Pass"), QStringLiteral("yes")},
                                    {QStringLiteral("X-Bad"), QStringLiteral("a\r\nX-Pass: no")}},
                        .subtitles = {{QUrl(address("extra.srt")), QStringLiteral("English")}},
                        .audio = {}});
        engine.load(source);
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);
        const auto hasSubtitles = [&] {
            return std::ranges::any_of(engine.tracks(), [](const MediaTrack &track) {
                return track.kind == TrackKind::Subtitle && track.title == u"English";
            });
        };
        QTRY_VERIFY(hasSubtitles());
        QVERIFY(titles.isEmpty()); // The file's own title does not replace the given one.

        // Other addresses do not get the headers.
        engine.load(QUrl(address("guarded?other")));
        QTRY_COMPARE(engine.state(), PlaybackState::Failed);
    }

    void playsSeparateSound()
    {
        MpvPlaybackEngine engine(createMpv(MpvMode::Headless));
        const auto selected = [&] {
            QStringList titles;
            for (const MediaTrack &track : engine.tracks()) {
                if (track.kind == TrackKind::Audio && track.selected)
                    titles << track.title;
            }
            return titles;
        };
        const QList<StreamRequest::Track> sound = {{QUrl(address("radio?1")), QStringLiteral("First")},
                                                   {QUrl(address("radio?2")), QStringLiteral("Second")}};
        // A picture without sound takes the first one ...
        const QUrl silent(address("silent.png"));
        engine.prepare({.source = silent, .title = {}, .headers = {}, .subtitles = {}, .audio = sound});
        engine.load(silent);
        QTRY_COMPARE(selected(), QStringList{QStringLiteral("First")});

        // ... and one that has sound keeps its own.
        const QUrl radio(address("radio"));
        engine.prepare({.source = radio, .title = {}, .headers = {}, .subtitles = {}, .audio = sound});
        engine.load(radio);
        QTRY_COMPARE(std::ranges::count(engine.tracks(), TrackKind::Audio, &MediaTrack::kind), 3);
        QCOMPARE(selected().size(), 1);
        QVERIFY(!selected().contains(u"First") && !selected().contains(u"Second"));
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
