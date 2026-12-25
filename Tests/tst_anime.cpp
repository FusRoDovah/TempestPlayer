#include "AniList.h"
#include "Anime/EpisodeLabel.h"
#include "AniListClient.h"
#include "Anime/AnimeMatch.h"
#include "Controllers/AnimeController.h"
#include "Controllers/VideoController.h"
#include "JsonSettingsStore.h"
#include "Services/StoreRunner.h"
#include "SqliteStore.h"
#include "Support/WaitForWrites.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>

using namespace tempest;
using Format = AnimeEntry::Format;

namespace {

AnimeEntry entry(int id, const QStringList &names, int episodes, Format format = Format::Series, const QStringList &synonyms = {}, int year = 0)
{
    AnimeEntry result;
    result.id = id;
    result.title = names.constFirst();
    result.english = names.constFirst();
    result.romaji = names.value(1);
    result.names = names;
    result.synonyms = synonyms;
    result.episodes = episodes;
    result.format = format;
    result.year = year;
    return result;
}

/// As AniList answered in December 2026, in its order.
const QList<AnimeEntry> kSlime{
    entry(101280, {"That Time I Got Reincarnated as a Slime", "Tensei Shitara Slime Datta Ken"}, 24, Format::Series, {"TenSura"}),
    entry(106509, {"That Time I Got Reincarnated as a Slime OAD", "Tensei Shitara Slime Datta Ken OVA"}, 5, Format::Ova),
    entry(139498, {"That Time I Got Reincarnated as a Slime the Movie: Scarlet Bond"}, 1, Format::Film),
    entry(108511, {"That Time I Got Reincarnated as a Slime Season 2", "Tensei Shitara Slime Datta Ken 2nd Season"}, 12, Format::Series, {"TenSura 2"}),
    entry(182205, {"That Time I Got Reincarnated as a Slime Season 4", "Tensei Shitara Slime Datta Ken 4th Season Part 1 & 2"}, 24),
    entry(116742, {"That Time I Got Reincarnated as a Slime Season 2 Part 2", "Tensei Shitara Slime Datta Ken 2nd Season Part 2"}, 12, Format::Series, {"Tensura 2"}),
    entry(146503, {"Tensei Shitara Slime Datta Ken: Sukuwareru Ramiris"}, 2, Format::Web, {"Tensura"}),
};
const QList<AnimeEntry> kTitan{
    entry(16498, {"Attack on Titan", "Shingeki no Kyojin"}, 25, Format::Series, {"SnK", "AoT"}),
    entry(110277, {"Attack on Titan Final Season", "Shingeki no Kyojin: The Final Season"}, 16, Format::Series, {"AoT 4", "Shingeki no Kyojin 4"}),
    entry(99147, {"Attack on Titan Season 3", "Shingeki no Kyojin Season 3"}, 12, Format::Series, {"AoT 3"}),
    entry(131681, {"Attack on Titan Final Season Part 2", "Shingeki no Kyojin: The Final Season Part 2"}, 12, Format::Series, {"AoT 4"}),
    entry(104578, {"Attack on Titan Season 3 Part 2", "Shingeki no Kyojin Season 3 Part 2"}, 10, Format::Series, {"AoT 3"}),
};
const QList<AnimeEntry> kHunter{
    entry(136, {"Hunter x Hunter", QStringLiteral("HUNTER\u00d7HUNTER")}, 62, Format::Series, {"HxH"}, 1999),
    entry(11061, {"Hunter x Hunter (2011)", QStringLiteral("HUNTER\u00d7HUNTER (2011)")}, 148, Format::Series, {"HxH"}, 2011),
    entry(137, {"Hunter x Hunter: Yorknew City"}, 8, Format::Ova, {"HxH"}, 2002),
};
const QList<AnimeEntry> kMob{
    entry(21507, {"Mob Psycho 100"}, 12),
    entry(101338, {"Mob Psycho 100 II"}, 13),
    entry(140439, {"Mob Psycho 100 III"}, 12),
};
const QList<AnimeEntry> kKaiju{
    entry(153288, {"Kaiju No. 8", "Kaijuu 8-gou"}, 12),
    entry(178754, {"Kaiju No. 8 Season 2", "Kaijuu 8-gou 2nd Season"}, 11),
};

class FakeFinder final : public IAnimeFinder {
public:
    void find(const Query &query, Done done) override
    {
        asked.append(query.id > 0 ? QString::number(query.id) : query.title);
        if (broken)
            return done(std::nullopt);
        QList<AnimeEntry> result;
        for (const QList<AnimeEntry> &list : {kSlime, kTitan}) {
            for (const AnimeEntry &item : list) {
                if (query.id > 0 ? item.id == query.id : item.names.contains(query.title) || item.synonyms.contains(query.title))
                    result = query.id > 0 ? QList{item} : list;
            }
        }
        done(result);
    }
    void cancel() override {}
    void loadCover(const AnimeEntry &item, CoverDone done) override { done(QUrl(QStringLiteral("file:///%1").arg(item.id))); }

    QStringList asked;
    bool broken = false;
};

} // namespace

class TestAnime : public QObject {
    Q_OBJECT
private slots:
    void matches_data()
    {
        QTest::addColumn<QList<AnimeEntry>>("entries");
        QTest::addColumn<QString>("title");
        QTest::addColumn<int>("season");
        QTest::addColumn<int>("last");
        QTest::addColumn<int>("id");
        QTest::addColumn<int>("episodes");
        QTest::addColumn<bool>("ofSeason");
        const QString slime = QStringLiteral("That Time I Got Reincarnated as a Slime");
        QTest::newRow("first season") << kSlime << slime << 1 << 13 << 101280 << 24 << true;
        QTest::newRow("season in two parts") << kSlime << slime << 2 << 24 << 108511 << 24 << true;
        QTest::newRow("two parts in one") << kSlime << slime << 4 << 1 << 182205 << 24 << true;
        QTest::newRow("season in the title") << kSlime << "Tensei Shitara Slime Datta Ken 2nd Season" << 1 << 5 << 108511 << 24 << true;
        QTest::newRow("short name") << kSlime << "Tensura" << 1 << 5 << 101280 << 24 << true;
        QTest::newRow("short name, second season") << kSlime << "tensura" << 2 << 5 << 108511 << 24 << true;
        QTest::newRow("unknown season") << kSlime << slime << 7 << 5 << 101280 << 0 << false;
        QTest::newRow("specials") << kSlime << slime << 0 << 5 << 101280 << 0 << false;
        QTest::newRow("numbered under another name") << kTitan << "Attack on Titan" << 4 << 28 << 110277 << 28 << true;
        QTest::newRow("third season") << kTitan << "Attack on Titan" << 3 << 22 << 99147 << 22 << true;
        QTest::newRow("original") << kHunter << "Hunter x Hunter" << 1 << 12 << 136 << 62 << true;
        QTest::newRow("remake by episodes") << kHunter << "Hunter x Hunter" << 1 << 148 << 11061 << 148 << true;
        QTest::newRow("remake by year") << kHunter << "Hunter x Hunter (2011)" << 1 << 1 << 11061 << 148 << true;
        QTest::newRow("number in the name") << kMob << "Mob Psycho 100" << 1 << 12 << 21507 << 12 << true;
        QTest::newRow("roman number") << kMob << "Mob Psycho 100" << 2 << 13 << 101338 << 13 << true;
        QTest::newRow("roman number in the title") << kMob << "Mob Psycho 100 III" << 1 << 2 << 140439 << 12 << true;
        QTest::newRow("digit in the name") << kKaiju << "Kaiju No. 8" << 1 << 12 << 153288 << 12 << true;
        QTest::newRow("digit in the name, second season") << kKaiju << "Kaiju No. 8" << 2 << 1 << 178754 << 11 << true;
        QTest::newRow("digit in the name, unknown season") << kKaiju << "Kaiju No. 8" << 3 << 1 << 153288 << 0 << false;
        QTest::newRow("only similar") << kSlime << "Slime" << 1 << 1 << 0 << 0 << true;
        QTest::newRow("a film is no series") << kSlime << "That Time I Got Reincarnated as a Slime the Movie: Scarlet Bond" << 1 << 1 << 0 << 0 << true;
        QTest::newRow("nothing") << QList<AnimeEntry>() << slime << 1 << 1 << 0 << 0 << true;
    }
    void matches()
    {
        QFETCH(QList<AnimeEntry>, entries);
        QFETCH(QString, title);
        QFETCH(int, season);
        QFETCH(int, last);
        const std::optional<AnimeMatch> match = matchAnime(title, season, last, entries);
        QTEST(match ? match->entry.id : 0, "id");
        if (match) {
            QTEST(match->episodes, "episodes");
            QTEST(match->ofSeason, "ofSeason");
        }
    }

    void takesTheSeasonOffATitle()
    {
        for (const auto *title : {"Name", "Name Season 2", "Name 2nd Season Part 2", "Name: Final Season", "Name 4th Season Part 1 & 2", "Name Part 2"})
            QCOMPARE(withoutSeason(QLatin1String(title)), QStringLiteral("Name"));
        QCOMPARE(withoutSeason(QStringLiteral("Kaiju No. 8")), QStringLiteral("Kaiju No. 8"));
        QCOMPARE(withoutSeason(QStringLiteral("Season 2")), QStringLiteral("Season 2"));
    }

    void readsEpisodesOfWebsites()
    {
        const struct {
            const char *text;
            EpisodeLabel label;
        } cases[] = {
            {"Episode 5", {0, 5}}, {"Episode 12: The 3 Sisters", {0, 12}}, {"Ep. 7", {0, 7}}, {"EP7 - Title", {0, 7}}, {"E1000", {0, 1000}},
            {"S02E12", {2, 12}}, {"S2 E5 - Title", {2, 5}}, {"Season 2 Episode 3", {2, 3}}, {"Folge 4", {0, 4}}, {"5", {0, 5}},
            {"#5", {0, 5}}, {"5 - Title", {0, 5}}, {"5. Title", {0, 5}}, {"\u7b2c5\u8a71", {0, 5}}, {"The Apothecary Diaries Episode 9 (Sub)", {0, 9}},
            {"Episode 12.5", {}}, {"Episode 1-2", {}}, {"12.5", {}}, {"Special 1", {}}, {"OVA Episode 1", {}}, {"Watch", {}}, {"3 Sisters", {}}, {"", {}},
            {"Series 4", {}},
        };
        for (const auto &[text, label] : cases) {
            const EpisodeLabel read = readEpisodeLabel(QString::fromUtf8(text));
            QVERIFY2(read == label, qPrintable(QStringLiteral("%1: %2 %3").arg(QString::fromUtf8(text)).arg(read.season).arg(read.number)));
        }
        QCOMPARE(withoutDubNote(QStringLiteral("Name (Dub)")), QStringLiteral("Name"));
        QCOMPARE(withoutDubNote(QStringLiteral("Name [English Dub] ")), QStringLiteral("Name"));
        QCOMPARE(withoutDubNote(QStringLiteral("Name (2019)")), QStringLiteral("Name (2019)"));
    }

    void cleansDescriptions()
    {
        QCOMPARE(AniList::plainText(QStringLiteral("One &amp; <i>two</i>&#039;s 1 < 2.<br><br>\n\nMore ~!he dies!~&mdash;end&hellip;<br>\n(Source: Yen Press)")),
                 QStringLiteral("One & two's 1 < 2.\n\nMore \u2014end\u2026"));
    }

    void asksAniList()
    {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        const QString base = QStringLiteral("http:") + QStringLiteral("//127.0.0.1:%1/").arg(server.serverPort());
        QStringList asked;
        int busy = 0;
        connect(&server, &QTcpServer::newConnection, this, [&] {
            QTcpSocket *socket = server.nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, socket, [&, socket, request = QByteArray()]() mutable {
                request += socket->readAll();
                const qsizetype end = request.indexOf("\r\n\r\n");
                const QByteArray head = request.left(end).toLower();
                const qsizetype length = head.indexOf("content-length: ");
                if (end < 0 || (length >= 0 && request.size() < end + 4 + head.mid(length + 16).split('\r').constFirst().toInt()))
                    return;
                QByteArray status = "200 OK";
                QByteArray type = "application/json";
                QByteArray body;
                if (head.startsWith("get")) {
                    asked.append(QStringLiteral("cover"));
                    type = request.contains("/page") ? "text/html" : "image/png";
                    body = "picture";
                } else {
                    const QJsonValue wanted = QJsonDocument::fromJson(request.mid(end + 4)).object().value(u"variables");
                    const QString title = wanted[u"search"].toString();
                    asked.append(title.isEmpty() ? QString::number(wanted[u"id"].toInt()) : title);
                    body = R"({"data":{"Page":{"media":[{"id":5,"title":{"romaji":"R","english":null,"native":"N"},"synonyms":["S"],)"
                           R"("format":"ONA","status":"FINISHED","episodes":null,"seasonYear":2020,"averageScore":80,"genres":["Action"],)"
                           R"("description":null,"coverImage":{"extraLarge":"https://a.example/b.jpg","large":null},"studios":{"nodes":[{"name":"T"}]}}]}}})";
                    if (title == u"Busy" && busy++ == 0)
                        status = "429 Too Many Requests\r\nRetry-After: 1";
                    if (title == u"Broken")
                        body = R"({"data":null,"errors":[{"message":"No"}]})";
                }
                socket->write("HTTP/1.1 " + status + "\r\nConnection: close\r\nContent-Type: " + type + "\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body);
                socket->disconnectFromHost();
            });
        });
        QTemporaryDir folder;
        AniListClient client({.address = QUrl(base), .gapMs = 200});
        AniList finder(client, folder.path());
        QList<std::optional<QList<AnimeEntry>>> answers;
        const auto find = [&](const IAnimeFinder::Query &query) {
            finder.find(query, [&](const std::optional<QList<AnimeEntry>> &entries) { answers.append(entries); });
        };
        find({.title = QStringLiteral("Some \"title\"")});
        QTRY_COMPARE(answers.size(), 1);
        QVERIFY(answers.constFirst());
        const AnimeEntry found = answers.constFirst()->value(0);
        QCOMPARE(found.id, 5);
        QCOMPARE(found.title, QStringLiteral("R"));
        QCOMPARE(found.native, QStringLiteral("N"));
        QCOMPARE(found.names, (QStringList{QStringLiteral("R"), QStringLiteral("N")}));
        QCOMPARE(found.format, Format::Web);
        QCOMPARE(found.episodes, 0);
        QCOMPARE(found.studio, QStringLiteral("T"));
        QCOMPARE(found.coverAddress, QStringLiteral("https://a.example/b.jpg"));

        // The same again is answered at once, others keep their distance.
        find({.title = QStringLiteral("some \"Title\"")});
        QCOMPARE(answers.size(), 2);
        QElapsedTimer timer;
        timer.start();
        find({.title = {}, .id = 5});
        QTRY_COMPARE(answers.size(), 3);
        QVERIFY(timer.elapsed() >= 100);
        QCOMPARE(asked, (QStringList{QStringLiteral("Some \"title\""), QStringLiteral("5")}));

        find({.title = QStringLiteral("Broken")});
        QTRY_COMPARE(answers.size(), 4);
        QVERIFY(!answers.constLast());
        // A cancelled search is never answered.
        find({.title = QStringLiteral("Gone")});
        finder.cancel();
        // It asks again by itself after the time that the server wants.
        timer.restart();
        find({.title = QStringLiteral("Busy")});
        QTRY_COMPARE_WITH_TIMEOUT(answers.size(), 5, 9000);
        QVERIFY(answers.constLast());
        QVERIFY(timer.elapsed() >= 4900);
        QVERIFY(!asked.contains(QStringLiteral("Gone")));

        AnimeEntry covered = found;
        covered.coverAddress = base + QStringLiteral("a");
        QList<QUrl> covers;
        const auto loadCover = [&] { finder.loadCover(covered, [&](const QUrl &cover) { covers.append(cover); }); };
        loadCover();
        QTRY_COMPARE(covers.size(), 1);
        QFile file(covers.constFirst().toLocalFile());
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), "picture");
        loadCover();
        QCOMPARE(covers.size(), 2);
        QCOMPARE(asked.count(QStringLiteral("cover")), 1);
        covered.coverAddress = base + QStringLiteral("page"); // No picture.
        loadCover();
        QTRY_COMPARE(covers.size(), 3);
        QVERIFY(covers.constLast().isEmpty());
        covered.coverAddress = QStringLiteral("file:///C:/secret.jpg");
        loadCover();
        QVERIFY(covers.constLast().isEmpty());
    }

    void findsAnimeInTheLibrary()
    {
        QTemporaryDir dir;
        StoreRunner runner([path = dir.filePath(QStringLiteral("library.db"))] { return std::make_unique<SqliteStore>(path); });
        runner.write([](IStore &store) {
            for (const auto *name : {"Attack on Titan S03E01", "Attack on Titan S03E13", "Attack on Titan S04E01", "Bosch S01E01", "Slime S01E01", "Slime S02E01", "Film (1927)"}) {
                const QString path = QStringLiteral("C:/v/%1.mkv").arg(QLatin1String(name));
                store.library().saveVideo({path, 1, 1}, name, QLatin1String(name), {.durationMs = 1000, .width = 0, .height = 0, .codec = {}, .picture = {}}, {}, {});
            }
        });
        JsonSettingsStore settings{QString()};
        waitForWrites(runner);
        VideoController videos(runner);
        FakeFinder finder;
        std::optional<AnimeController> anime(std::in_place, videos, settings, finder);
        const auto titles = [&] {
            QStringList result;
            for (int row = 0; row < anime->list()->rowCount(); ++row)
                result.append(anime->list()->index(row, 0).data(Qt::UserRole + 1).toString());
            return result.join(u'|');
        };
        QTRY_COMPARE(videos.seriesTotal(), 3);
        QTest::qWait(30);
        QVERIFY(finder.asked.isEmpty()); // Nothing without permission.
        QCOMPARE(titles(), QString());

        finder.broken = true;
        anime->setOnline(true);
        QTRY_VERIFY(anime->hasFailed());
        QCOMPARE(finder.asked.size(), 1);
        videos.reload(); // Does not insist.
        QTest::qWait(50);
        QCOMPARE(finder.asked.size(), 1);
        finder.broken = false;
        finder.asked.clear();
        anime->retry();
        QTRY_COMPARE(anime->waiting(), 0);
        QTRY_COMPARE(titles(), QStringLiteral("Attack on Titan"));
        QCOMPARE(finder.asked, (QStringList{QStringLiteral("Attack on Titan"), QStringLiteral("Bosch"), QStringLiteral("Slime")}));

        videos.openSeries(QStringLiteral("attackontitan"));
        QCOMPARE(anime->details().value(QStringLiteral("id")).toInt(), 99147);
        QCOMPARE(anime->details().value(QStringLiteral("episodes")).toInt(), 22);
        videos.opened()->setSeason(4);
        QCOMPARE(anime->details().value(QStringLiteral("id")).toInt(), 110277);
        // Which series has an entry, also one that is a later part of a season.
        QCOMPARE(anime->seriesWith(110277), (QVariantMap{{QStringLiteral("series"), QStringLiteral("attackontitan")}, {QStringLiteral("season"), 4}}));
        QCOMPARE(anime->seriesWith(104578).value(QStringLiteral("season")).toInt(), 3);
        QVERIFY(anime->seriesWith(1).isEmpty());

        // The titles can be in another language, everywhere.
        finder.asked.clear();
        anime->setTitles(AnimeController::RomajiTitles);
        QCOMPARE(titles(), QStringLiteral("Shingeki no Kyojin"));
        QCOMPARE(videos.opened()->title(), QStringLiteral("Shingeki no Kyojin"));
        videos.setSearchText(QStringLiteral("titan S04E01")); // The files keep theirs.
        QCOMPARE(videos.videos()->index(0, 0).data(Qt::UserRole + 1).toString(), QStringLiteral("Shingeki no Kyojin S4 E1"));
        videos.setSearchText({});
        videos.reload();
        QTest::qWait(50);
        QCOMPARE(titles(), QStringLiteral("Shingeki no Kyojin"));
        QVERIFY(finder.asked.isEmpty());
        anime->setTitles(AnimeController::FileTitles);
        QCOMPARE(titles(), QStringLiteral("Attack on Titan"));

        // The user knows better.
        videos.openSeries(QStringLiteral("slime"));
        QVERIFY(anime->details().isEmpty());
        anime->search(QStringLiteral(" TenSura "));
        QTRY_COMPARE(anime->searchState(), AnimeController::Searched);
        QCOMPARE(anime->results().size(), kSlime.size());
        anime->choose(101280);
        QVERIFY(anime->isChosen());
        QCOMPARE(anime->details().value(QStringLiteral("episodes")).toInt(), 24);
        videos.opened()->setSeason(2);
        QCOMPARE(anime->details().value(QStringLiteral("id")).toInt(), 101280);
        QCOMPARE(anime->details().value(QStringLiteral("ofSeason")).toBool(), false);
        QCOMPARE(titles(), QStringLiteral("Attack on Titan|Slime"));
        videos.openSeries(QStringLiteral("attackontitan"));
        anime->dismiss();
        QVERIFY(anime->details().isEmpty());
        QCOMPARE(titles(), QStringLiteral("Slime"));

        // That is still known after a restart.
        anime.reset();
        finder.asked.clear();
        anime.emplace(videos, settings, finder);
        QTRY_COMPARE(titles(), QStringLiteral("Slime"));
        QTRY_COMPARE(anime->waiting(), 0);
        QVERIFY(finder.asked.contains(QStringLiteral("101280")));
        QVERIFY(!finder.asked.contains(QStringLiteral("Attack on Titan")));
        videos.openSeries(QStringLiteral("attackontitan"));
        anime->decideAutomatically();
        QTRY_COMPARE(titles(), QStringLiteral("Attack on Titan|Slime"));

        anime->setOnline(false);
        QTRY_COMPARE(titles(), QString());
        QVERIFY(anime->details().isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestAnime)
#include "tst_anime.moc"
