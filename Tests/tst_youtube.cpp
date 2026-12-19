#include "Playback/YouTubeLink.h"
#include "YouTubeEngine.h"

#include <QSignalSpy>
#include <QTcpSocket>
#include <QTest>

using namespace tempest;

/// Plays the part of the web view and YouTube's player inside it.
class TestYouTube : public QObject {
    Q_OBJECT

    static QByteArray request(const QUrl &page, const QByteArray &method, const QByteArray &path, const QByteArray &body = {})
    {
        QTcpSocket socket;
        socket.connectToHost(QHostAddress::LocalHost, quint16(page.port()));
        socket.write(method + ' ' + path + " HTTP/1.1\r\nHost: " + page.host().toUtf8()
                     + "\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\n\r\n");
        socket.write(body.first(body.size() / 2)); // Arrives in pieces.
        QTest::qWait(20);
        socket.write(body.mid(body.size() / 2));
        QByteArray answer;
        [&] { QTRY_VERIFY((answer += socket.readAll()).contains("\r\n\r\n")); }();
        QTest::qWait(20);
        return answer + socket.readAll();
    }

    static void report(const YouTubeEngine &engine, const QByteArray &json)
    {
        QVERIFY(request(engine.page(), "POST", engine.page().path().toUtf8(), json).startsWith("HTTP/1.1 204"));
    }

private slots:
    void understandsLinks_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<QString>("address");
        QTest::addColumn<int>("seconds");
        const QString video = QStringLiteral("https://www.youtube.com/watch?v=aqz-KE-bpKQ");
        QTest::newRow("video") << video << video << 0;
        QTest::newRow("tracking") << QStringLiteral("http://m.youtube.com/watch?si=x&v=aqz-KE-bpKQ&feature=share") << video << 0;
        QTest::newRow("short address") << QStringLiteral("https://youtu.be/aqz-KE-bpKQ?t=90") << video << 90;
        QTest::newRow("time") << QStringLiteral("https://www.youtube.com/watch?v=aqz-KE-bpKQ&t=1h2m3s") << video << 3723;
        QTest::newRow("shorts") << QStringLiteral("https://youtube.com/shorts/aqz-KE-bpKQ") << video << 0;
        QTest::newRow("live") << QStringLiteral("https://www.youtube.com/live/aqz-KE-bpKQ") << video << 0;
        QTest::newRow("playlist") << QStringLiteral("https://www.youtube.com/playlist?list=PL123-abc")
                                  << QStringLiteral("https://www.youtube.com/playlist?list=PL123-abc") << 0;
        QTest::newRow("in a playlist") << video + QStringLiteral("&list=PL123") << video + QStringLiteral("&list=PL123") << 0;
        QTest::newRow("channel") << QStringLiteral("https://www.youtube.com/@Blender") << QString() << 0;
        QTest::newRow("other site") << QStringLiteral("https://notyoutube.com/watch?v=aqz-KE-bpKQ") << QString() << 0;
        QTest::newRow("script") << QStringLiteral("https://youtu.be/\"};alert(1)") << QString() << 0;
    }

    void understandsLinks()
    {
        QFETCH(QString, text);
        QFETCH(QString, address);
        QFETCH(int, seconds);
        const std::optional<YouTubeLink> link = YouTubeLink::parse(QUrl(text));
        QCOMPARE(link ? link->address().toString() : QString(), address);
        if (link)
            QCOMPARE(link->startMs, seconds * 1000);
    }

    void playsThroughThePage()
    {
        YouTubeEngine engine;
        QSignalSpy scripts(&engine, &YouTubeEngine::scriptRequested);
        QSignalSpy titles(&engine, &IPlaybackEngine::titleChanged);
        QSignalSpy finished(&engine, &IPlaybackEngine::finished);
        const auto lastScript = [&] { return scripts.isEmpty() ? QString() : scripts.constLast().constFirst().toString(); };
        engine.setVolume(0.4);
        engine.load(QUrl(QStringLiteral("https://youtu.be/aqz-KE-bpKQ?t=5")));
        QCOMPARE(engine.state(), PlaybackState::Loading);
        QVERIFY(engine.hasVideo());
        QCOMPARE(engine.page().host(), QStringLiteral("tempestplayer.localhost"));
        const QByteArray page = request(engine.page(), "GET", engine.page().path().toUtf8());
        QVERIFY(page.startsWith("HTTP/1.1 200"));
        QVERIFY(page.contains("\"aqz-KE-bpKQ\"") && page.contains("\"volume\":40") && page.contains("\"start\":5"));
        QVERIFY(request(engine.page(), "GET", "/").startsWith("HTTP/1.1 404")); // Without the secret.

        report(engine, R"({"seeks":0,"ready":true,"state":-1,"position":0,"duration":635,"title":""})");
        QCOMPARE(engine.state(), PlaybackState::Loading);
        report(engine, R"({"seeks":0,"state":1,"position":5.5,"duration":635,"title":"Bunny","last":true})");
        QCOMPARE(engine.state(), PlaybackState::Playing);
        QCOMPARE(engine.positionMs(), 5'500);
        QCOMPARE(engine.durationMs(), 635'000);
        QCOMPARE(titles.count(), 1);

        engine.seek(60'000);
        QCOMPARE(lastScript(), QStringLiteral("tp.seek(1, 60.000)"));
        report(engine, R"({"seeks":0,"state":1,"position":6,"duration":635})"); // From before.
        QCOMPARE(engine.positionMs(), 60'000);

        // Out of sight it pauses, and asks to be seen before going on.
        QSignalSpy show(&engine, &YouTubeEngine::showRequested);
        engine.setShown(false);
        QCOMPARE(lastScript(), QStringLiteral("tp.pause()"));
        report(engine, R"({"seeks":1,"state":2,"position":60,"duration":635})");
        QCOMPARE(engine.state(), PlaybackState::Paused);
        engine.play();
        QCOMPARE(show.count(), 1);
        QCOMPARE(lastScript(), QStringLiteral("tp.pause()"));
        engine.setShown(true);
        QCOMPARE(lastScript(), QStringLiteral("tp.play()"));

        report(engine, R"({"seeks":1,"state":0,"position":635,"duration":635,"last":false})");
        QCOMPARE(finished.count(), 0); // The playlist goes on.
        report(engine, R"({"seeks":1,"state":0,"position":635,"duration":635,"last":true})");
        QCOMPARE(finished.count(), 1);
        engine.stop();
        QVERIFY(engine.page().isEmpty());
        QVERIFY(!engine.hasVideo());
    }

    void reportsErrors()
    {
        YouTubeEngine engine;
        QList<PlaybackErrorKind> errors;
        connect(&engine, &IPlaybackEngine::errorOccurred, this, [&](const PlaybackError &error) { errors << error.kind; });
        engine.load(QUrl(QStringLiteral("https://youtu.be/aqz-KE-bpKQ")));
        const QUrl old = engine.page();
        report(engine, R"({"error":150})");
        QCOMPARE(engine.state(), PlaybackState::Failed);
        engine.load(QUrl(QStringLiteral("https://youtu.be/aqz-KE-bpKQ")));
        QVERIFY(request(old, "POST", old.path().toUtf8(), R"({"error":150})").startsWith("HTTP/1.1 404")); // Too late.
        QCOMPARE(engine.state(), PlaybackState::Loading);
        report(engine, R"({"error":"offline"})");
        engine.load(QUrl(QStringLiteral("https://example.com/")));
        QTRY_COMPARE(errors, (QList{PlaybackErrorKind::AccessDenied, PlaybackErrorKind::Network, PlaybackErrorKind::Internal}));
    }
};

QTEST_GUILESS_MAIN(TestYouTube)
#include "tst_youtube.moc"
