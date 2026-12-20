#include "Controllers/LyricsController.h"
#include "Controllers/PlaybackController.h"
#include "JsonSettingsStore.h"
#include "LrclibLyrics.h"
#include "Lyrics/LatinReading.h"
#include "Support/FakePlaybackEngine.h"
#include "TagReader.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <QUrlQuery>

#include <taglib/fileref.h>
#include <taglib/tpropertymap.h>

using namespace tempest;

namespace {

class FakeFinder final : public ILyricsFinder {
public:
    void find(const Song &song, Done done) override
    {
        songs.append(song);
        waiting = std::move(done);
    }
    void cancel() override { waiting = {}; }

    QList<Song> songs;
    Done waiting;
};

QJsonObject record(const QString &title, const QString &artist, double seconds, const QString &timed, const QString &plain = {})
{
    return {{QStringLiteral("trackName"), title}, {QStringLiteral("artistName"), artist}, {QStringLiteral("duration"), seconds},
            {QStringLiteral("syncedLyrics"), timed}, {QStringLiteral("plainLyrics"), plain}};
}

} // namespace

class TestLyrics : public QObject {
    Q_OBJECT

private slots:
    void readsTimes()
    {
        const QList<LyricLine> lines = parseLyrics(QStringLiteral(
            "[ti:Song]\r\n[offset:+100]\r\n\r\n[00:05.5]Two\r\n[00:01.10][1:00:250] One <00:01.50>more\r\n[00:05.50]Zwei\r\n[00:08]\r\n[00:09]\r\nno time\r\n"));
        QCOMPARE(lines, (QList<LyricLine>{{1000, QStringLiteral("One more")}, {5400, QStringLiteral("Two\nZwei")},
                                          {7900, QString()}, {60150, QStringLiteral("One more")}}));
        QCOMPARE(parseLyrics(QStringLiteral("\n\nA\n\n\nB [live]\n")),
                 (QList<LyricLine>{{-1, QStringLiteral("A")}, {-1, QString()}, {-1, QStringLiteral("B [live]")}}));
        QVERIFY(parseLyrics(QString()).isEmpty());
        QVERIFY(parseLyrics(QStringLiteral("[ar:Somebody]\n[00:01]\n")).isEmpty());
        QVERIFY(parseLyrics(QString(2, QChar::Null)).isEmpty());
    }

    void decodes()
    {
        const QString text = QStringLiteral("사랑 é");
        QCOMPARE(decodeLyrics(text.toUtf8()), text);
        QCOMPARE(decodeLyrics("\xEF\xBB\xBF" + text.toUtf8()), text);
        QCOMPARE(decodeLyrics(QByteArray("\xFF\xFE") + QByteArray(reinterpret_cast<const char *>(text.utf16()), text.size() * 2)), text);
        QVERIFY(decodeLyrics("caf\xE9 au lait").startsWith(u"caf"));
    }

    void readsInLatinLetters_data()
    {
        QTest::addColumn<QString>("line");
        QTest::addColumn<QString>("reading");
        const auto row = [](const char *line, const char *reading) {
            QTest::newRow(reading) << QString::fromUtf8(line) << QString::fromLatin1(reading);
        };
        // Examples from the rules of the Revised Romanization.
        row("백마 종로 왕십리", "baengma jongno wangsimni");
        row("별내 신라", "byeollae silla");
        row("해돋이 같이 굳히다", "haedoji gachi guchida");
        row("좋고 놓다 잡혀 낳지", "joko nota japyeo nachi");
        row("압구정 낙동강", "apgujeong nakdonggang");
        row("구미 영동 백암 옥천 합덕 호법 월곶 벚꽃 한밭", "gumi yeongdong baegam okcheon hapdeok hobeop wolgot beotkkot hanbat");
        row("사랑해, oh baby!", "saranghae, oh baby!");
        row("없어 읽어 괜찮아 한국어", "eopseo ilgeo gwaenchana hangugeo");
        row("감사합니다 좋은", "gamsahamnida joeun");
        row("못해 막내", "motae mangnae");
        row("너의love", "neoui love");
        // Kana.
        row("さくら さくら", "sakura sakura");
        row("きっと ずっと まっちゃ", "kitto zutto matcha");
        row("きゃりーぱみゅぱみゅ", "kyariipamyupamyu");
        row("ラブ・ソング", "rabu songu");
        row("しんいち かんぱい", "shin'ichi kanpai");
        row("パーティー ファイト ウィンク", "paatii faito winku");
        row("きみ は、ここ へ", "kimi wa, koko e");
        row("ｶﾗｵｹ", "karaoke");
    }

    void readsInLatinLetters()
    {
        QFETCH(QString, line);
        QFETCH(QString, reading);
        QCOMPARE(latinReading(line), reading);
    }

    void leavesOthersAlone()
    {
        QCOMPARE(latinReading(QStringLiteral("Hello, world")), QString());
        QCOMPARE(latinReading(QStringLiteral("君の名は")), QString());
        QCOMPARE(latinReading(QStringLiteral("♪ ー ・")), QString());
        QCOMPARE(latinReading(QString()), QString());
    }

    void readsTags()
    {
        QTemporaryDir folder;
        for (const auto *name : {"sample.mp3", "sample.flac", "sample.m4a", "sample.ogg"}) {
            const QString path = folder.filePath(QLatin1String(name));
            QVERIFY(QFile::copy(QStringLiteral(TEMPEST_FIXTURES "/Music/") + QLatin1String(name), path));
            QCOMPARE(readLyrics(path), QString());
            const auto write = [&](const std::wstring &text) {
                TagLib::FileRef file(path.toStdWString().c_str());
                TagLib::PropertyMap tags = file.properties();
                tags.replace("LYRICS", TagLib::StringList(TagLib::String(text)));
                file.setProperties(tags);
                return file.save();
            };
            QVERIFY(write(L"[00:01]\uc0ac\ub791"));
            QCOMPARE(readLyrics(path), QStringLiteral("[00:01]사랑"));
        }
        QCOMPARE(readLyrics(folder.filePath(QStringLiteral("missing.mp3"))), QString());
    }

    void showsLyrics()
    {
        QTemporaryDir folder;
        const auto song = [&](const char *name, const QByteArray &lyrics) {
            const QString path = folder.filePath(QLatin1String(name));
            QFile file(path + QStringLiteral(".mp3"));
            const bool isWritten = file.open(QIODevice::WriteOnly) && file.write("x") == 1;
            if (!lyrics.isEmpty()) {
                QFile words(path + QStringLiteral(".lrc"));
                if (!words.open(QIODevice::WriteOnly) || words.write(lyrics) < 0)
                    return TrackItem{};
            }
            TrackItem item;
            item.id = isWritten ? QLatin1String(name) : QString();
            item.title = QLatin1String(name);
            item.artist = QStringLiteral("Singer");
            item.path = file.fileName();
            return item;
        };
        FakePlaybackEngine engine;
        JsonSettingsStore settings{QString()};
        PlaybackController player(engine, settings);
        FakeFinder finder;
        LyricsController lyrics(player, settings,
                                [](const QString &path) { return path.endsWith(u"tagged.mp3") ? QStringLiteral("Inside") : QString(); }, finder);
        player.playTracks({song("own", "[00:01]One\n[00:03]\xEB\x91\x98"), song("tagged", {}), song("none", {}), song("other", {})}, 0);
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);
        QTest::qWait(50);
        QCOMPARE(lyrics.state(), LyricsController::Idle); // Nobody looks.

        lyrics.setWatching(true);
        QTRY_COMPARE(lyrics.state(), LyricsController::Ready);
        QVERIFY(lyrics.isTimed());
        QVERIFY(!lyrics.isFound());
        QCOMPARE(lyrics.language(), QStringLiteral("ko"));
        QCOMPARE(lyrics.lineList().at(1).toMap().value(QStringLiteral("reading")).toString(), QStringLiteral("dul"));
        QCOMPARE(lyrics.current(), -1);
        engine.advance(1500);
        QCOMPARE(lyrics.current(), 0);
        lyrics.play(1);
        QCOMPARE(engine.positionMs(), 3000);
        QCOMPARE(lyrics.current(), 1);

        player.next();
        QCOMPARE(lyrics.current(), -1);
        QTRY_COMPARE(lyrics.state(), LyricsController::Ready);
        QVERIFY(!lyrics.isTimed());
        lyrics.play(0); // Has no time.

        // Asks the internet only if allowed.
        player.next();
        QTRY_COMPARE(lyrics.state(), LyricsController::Missing);
        QVERIFY(finder.songs.isEmpty());
        lyrics.setOnline(true);
        QTRY_COMPARE(finder.songs.size(), 1);
        QCOMPARE(finder.songs.constFirst().title, QStringLiteral("none"));
        QCOMPARE(finder.songs.constFirst().durationMs, FakePlaybackEngine::kDurationMs);
        finder.waiting(std::nullopt);
        QCOMPARE(lyrics.state(), LyricsController::Failed);
        lyrics.retry();
        QTRY_COMPARE(finder.songs.size(), 2);
        finder.waiting(QStringLiteral("[00:00]Found"));
        QCOMPARE(lyrics.state(), LyricsController::Ready);
        QVERIFY(lyrics.isFound());

        player.next();
        QTRY_COMPARE(finder.songs.size(), 3);
        finder.waiting(QString());
        QCOMPARE(lyrics.state(), LyricsController::Missing);

        // A file without an artist is not looked up.
        player.open(QUrl::fromLocalFile(folder.filePath(QStringLiteral("none.mp3"))));
        QTRY_COMPARE(lyrics.state(), LyricsController::Missing);
        QCOMPARE(finder.songs.size(), 3);
    }

    void choosesTheSong()
    {
        const ILyricsFinder::Song song{QStringLiteral("A, B"), {}, QStringLiteral("Song (feat. B)"), 200'000};
        const QString timed = QStringLiteral("[00:01]x");
        QCOMPARE(LrclibLyrics::lyricsFor(song, {record(QStringLiteral("Song"), QStringLiteral("A"), 260, QStringLiteral("long")),
                                                record(QStringLiteral("Song Two"), QStringLiteral("A"), 200, QStringLiteral("two")),
                                                record(QStringLiteral("Song"), QStringLiteral("C"), 200, QStringLiteral("cover")),
                                                record(QStringLiteral("Song"), QStringLiteral("A"), 200, {}, QStringLiteral("plain")),
                                                record(QStringLiteral("song"), QStringLiteral("a & b"), 201.5, timed)}), timed);
        QCOMPARE(LrclibLyrics::lyricsFor(song, {}), QString());
    }

    void asksLrclib()
    {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        QList<QUrl> asked;
        QByteArray agent;
        connect(&server, &QTcpServer::newConnection, this, [&] {
            QTcpSocket *socket = server.nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, socket, [&, socket] {
                const QByteArray request = socket->readAll();
                const QUrl url(QString::fromLatin1(request.split(' ').value(1)));
                asked.append(url);
                agent = request;
                const QString title = QUrlQuery(url).queryItemValue(QStringLiteral("track_name"), QUrl::FullyDecoded);
                QByteArray status = "200 OK";
                QByteArray body = "[]";
                if (title == u"Exact & more")
                    body = QJsonDocument(record(title, QStringLiteral("A"), 10, QStringLiteral("[00:01]é"))).toJson();
                else if (title == u"Busy")
                    status = "429 Too Many Requests\r\nRetry-After: 60";
                else if (url.path().endsWith(u"get"))
                    status = "404 Not Found";
                socket->write("HTTP/1.1 " + status + "\r\nConnection: close\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body);
                socket->disconnectFromHost();
            });
        });
        QTemporaryDir folder;
        const QUrl address(QStringLiteral("http:") + QStringLiteral("//127.0.0.1:%1/api/").arg(server.serverPort()));
        LrclibLyrics finder({.folder = folder.path(), .address = address, .delayMs = 0});
        QList<std::optional<QString>> answers;
        const auto find = [&](const char *title) {
            finder.find({QStringLiteral("A"), {}, QString::fromLatin1(title), 10'000},
                        [&](const std::optional<QString> &lyrics) { answers.append(lyrics); });
        };

        find("Skipped");
        find("Exact & more");
        QTRY_COMPARE(answers.size(), 1);
        QCOMPARE(answers.constLast(), QStringLiteral("[00:01]é"));
        QCOMPARE(asked.size(), 1);
        QVERIFY(agent.contains("User-Agent: TempestPlayer/"));
        find("Exact & more"); // Known by now.
        QCOMPARE(answers.size(), 2);
        QCOMPARE(answers.constLast(), QStringLiteral("[00:01]é"));

        find("Unknown");
        QTRY_COMPARE(answers.size(), 3);
        QCOMPARE(answers.constLast(), QString());
        QCOMPARE(asked.size(), 3);
        QVERIFY(asked.constLast().path().endsWith(u"search"));

        find("Busy");
        QTRY_COMPARE(answers.size(), 4);
        QVERIFY(!answers.constLast());
        find("Another"); // The server asked to wait.
        QCOMPARE(answers.size(), 5);
        QVERIFY(!answers.constLast());
        QCOMPARE(asked.size(), 4);
    }
};

QTEST_GUILESS_MAIN(TestLyrics)
#include "tst_lyrics.moc"
