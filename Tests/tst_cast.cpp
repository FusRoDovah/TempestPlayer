#include "AniListClient.h"
#include "Controllers/CastController.h"
#include "Controllers/ExtensionController.h"
#include "JsonSettingsStore.h"
#include "Controllers/RelatedController.h"
#include "OnlineCast.h"
#include "OnlineRelated.h"
#include "Support/FakeExtensionHost.h"

#include <QJsonDocument>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>

using namespace tempest;

namespace {

/// Answers for AniList (POST) as well as for TVmaze and Cinemeta (GET).
class FakeServices : public QTcpServer {
public:
    FakeServices()
    {
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this] {
            QTcpSocket *socket = nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, socket, [this, socket, request = QByteArray()]() mutable {
                request += socket->readAll();
                const qsizetype end = request.indexOf("\r\n\r\n");
                const QByteArray head = request.left(end).toLower();
                const qsizetype length = head.indexOf("content-length: ");
                if (end < 0 || (length >= 0 && request.size() < end + 4 + head.mid(length + 16).split('\r').constFirst().toInt()))
                    return;
                QString path = QString::fromUtf8(request.split(' ').value(1));
                if (request.startsWith("POST")) {
                    const QJsonValue wanted = QJsonDocument::fromJson(request.mid(end + 4)).object().value(u"variables");
                    path = wanted[u"id"].isDouble() ? QStringLiteral("people %1").arg(wanted[u"id"].toInt()) : QStringLiteral("anime ") + wanted[u"search"].toString();
                }
                asked.append(path);
                const QByteArray body = answers.value(path, path.startsWith(u"anime ") ? R"({"data":{"Page":{"media":[]}}})" : "").replace('\'', '"');
                const QByteArray status = isBroken ? "500 Broken" : body.isEmpty() ? "404 Not Found" : "200 OK";
                socket->write("HTTP/1.1 " + status + "\r\nConnection: close\r\nContent-Type: application/json\r\nContent-Length: "
                              + QByteArray::number(isBroken ? 0 : body.size()) + "\r\n\r\n" + (isBroken ? QByteArray() : body));
                socket->disconnectFromHost();
            });
        });
    }
    QString address() const { return QStringLiteral("http:") + QStringLiteral("//127.0.0.1:%1").arg(serverPort()); }

    QHash<QString, QByteArray> answers; ///< By path; with single quotes, for readability.
    QStringList asked;
    bool isBroken = false;
};

class FakeCast final : public ICastFinder {
public:
    void find(const Query &query, Done answer) override
    {
        asked = query;
        done = std::move(answer);
    }
    void cancel() override { done = {}; }
    Query asked;
    Done done;
};

class FakeRelated final : public IRelatedFinder {
public:
    void find(const Query &query, Done answer) override
    {
        asked = query;
        done = std::move(answer);
    }
    void cancel() override { done = {}; }
    Query asked;
    Done done;
};

} // namespace

class TestCast : public QObject {
    Q_OBJECT

    static QJsonValue json(const char *text) { return QJsonDocument::fromJson('[' + QByteArray(text).replace('\'', '"') + ']').array().at(0); }

private slots:
    void asksTheRightService()
    {
        FakeServices services;
        services.answers = {
            {QStringLiteral("anime Slime"), "{'data':{'Page':{'media':[{'id':5,'title':{'english':'Slime'},'format':'TV','episodes':24,'seasonYear':2018},"
                                            "{'id':6,'title':{'english':'Slime Season 2'},'format':'TV','episodes':12,'seasonYear':2021},"
                                            "{'id':7,'title':{'romaji':'Suraimu'},'synonyms':['Slime'],'format':'MOVIE','episodes':1,'seasonYear':2022}]}}}"},
            {QStringLiteral("people 7"), "{'data':{'Media':{'one':{'edges':[{'role':'MAIN','node':{'name':{'full':'Hiiro'}}}]},'two':{'edges':[]}}}}"},
            {QStringLiteral("people 5"), "{'data':{'Media':{'siteUrl':'https://a.example/5','one':{'edges':[{'role':'MAIN','node':{'name':{'full':'Rimuru  Tempest'},'image':{'large':'https://a.example/r.png'}},"
                                         "'voiceActorRoles':[{'voiceActor':{'name':{'full':'Miho Okasaki'},'languageV2':'Japanese','image':{'large':'https://a.example/large/default.jpg'}}},"
                                         "{'voiceActor':null},{'voiceActor':{'name':{'full':'Brittney Karbowski'},'languageV2':'English','image':null}}]}]},"
                                         "'two':{'edges':[{'role':'SUPPORTING','node':{'name':{'full':'Shizu'},'image':null},'voiceActorRoles':[]}]}}}}"},
            {QStringLiteral("people 6"), "{'data':{'Media':{'siteUrl':'https://a.example/6','one':{'edges':[{'role':'MAIN','node':{'name':{'full':'Milim'}}}]},'two':{'edges':[]}}}}"},
            {QStringLiteral("/tv/lookup/shows?imdb=tt1"), "{'id':1,'name':'Slime','type':'Animation','language':'Japanese'}"},
            {QStringLiteral("/tv/lookup/shows?imdb=tt5"), "{'id':5,'name':'Slime','type':'Animation','language':'Chinese'}"},
            {QStringLiteral("/tv/lookup/shows?imdb=tt2"), "{'id':2,'name':'Dark','type':'Scripted','language':'German','premiered':'2017-12-01','url':'https://t.example/2'}"},
            {QStringLiteral("/tv/search/shows?q=Dark"), "[{'show':{'id':9,'name':'Dark Matter'}},{'show':{'id':2,'name':'Dark','premiered':'2017-12-01','url':'https://t.example/2'}}]"},
            {QStringLiteral("/tv/shows/2/cast"), "[{'person':{'name':'Louis Hofmann','image':{'medium':'https://t.example/l.jpg'}},'character':{'name':'Jonas'},'voice':false},"
                                                 "{'person':{'name':'Andreas Pietschmann','image':null},'character':{'name':'Jonas'},'voice':false},{'person':{'name':'X'},'character':{'name':'Y'},'voice':true}]"},
            {QStringLiteral("/cm/meta/movie/tt3.json"), "{'meta':{'name':'Metropolis','year':'1927','genres':['Drama'],'country':'Germany','cast':['Brigitte Helm','Alfred Abel']}}"},
            {QStringLiteral("/cm/catalog/movie/top/search=Metropolis.json"), "{'metas':[{'id':'tt9','name':'Metropolis 2'},{'id':'tt3','name':'Metropolis'}]}"},
            {QStringLiteral("/cm/meta/movie/tt4.json"), "{'meta':{'name':'Slime','genres':['Animation'],'country':'China, United States','cast':['Somebody']}}"},
        };
        AniListClient client({.address = QUrl(services.address()), .gapMs = 1});
        OnlineCast finder(client, {.tvmaze = services.address() + QStringLiteral("/tv"), .cinemeta = services.address() + QStringLiteral("/cm")});
        std::optional<Cast> cast;
        bool isAnswered = false;
        const auto find = [&](const ICastFinder::Query &query) {
            isAnswered = false;
            services.asked.clear();
            finder.find(query, [&](const std::optional<Cast> &found) {
                cast = found;
                isAnswered = true;
            });
            return QTest::qWaitFor([&] { return isAnswered; }, 5000);
        };

        // Anime, from an extension.
        QVERIFY(find({.title = QStringLiteral("Slime (Dub)"), .episodes = 24}));
        QVERIFY(cast);
        QCOMPARE(cast->title, QStringLiteral("Slime"));
        QCOMPARE(cast->year, 2018);
        QCOMPARE(cast->page, QStringLiteral("https://a.example/5"));
        QCOMPARE(cast->roles.size(), 2);
        QCOMPARE(cast->roles.at(0).character, QStringLiteral("Rimuru Tempest"));
        QVERIFY(cast->roles.at(0).isMain);
        QCOMPARE(cast->roles.at(0).actors.size(), 2);
        QCOMPARE(cast->roles.at(0).actors.at(0).picture, QString());
        QVERIFY(!cast->roles.at(1).isMain);
        // The same again needs nobody; another season is another entry.
        QVERIFY(find({.title = QStringLiteral("Slime"), .episodes = 24}));
        QVERIFY(services.asked.isEmpty());
        QCOMPARE(cast->roles.size(), 2);
        QVERIFY(find({.title = QStringLiteral("Slime"), .season = 2, .episodes = 12}));
        QCOMPARE(cast->title, QStringLiteral("Slime Season 2"));

        // By IMDb ID: TVmaze says whether it is anime.
        QVERIFY(find({.title = QStringLiteral("Slime"), .imdb = QStringLiteral("tt1"), .episodes = 24}));
        QCOMPARE(cast->service, QStringLiteral("AniList"));
        QVERIFY(find({.title = QStringLiteral("Slime"), .imdb = QStringLiteral("tt5"), .episodes = 24}));
        QCOMPARE(cast->service, QStringLiteral("AniList")); // Also from China.
        QVERIFY(find({.title = QStringLiteral("Whatever"), .imdb = QStringLiteral("tt2")}));
        QCOMPARE(services.asked, (QStringList{QStringLiteral("/tv/lookup/shows?imdb=tt2"), QStringLiteral("/tv/shows/2/cast")}));
        QCOMPARE(cast->service, QStringLiteral("TVmaze"));
        QCOMPARE(cast->year, 2017);
        QCOMPARE(cast->roles.size(), 2);
        QCOMPARE(cast->roles.at(0).actors.size(), 2);
        QVERIFY(cast->roles.at(1).isVoice);

        // By title, which has to be the same.
        QVERIFY(find({.title = QStringLiteral("Dark")}));
        QCOMPARE(cast->title, QStringLiteral("Dark"));
        QVERIFY(find({.title = QStringLiteral("Dark Season 2")}));
        QCOMPARE(cast->title, QStringLiteral("Dark"));
        QVERIFY(find({.title = QStringLiteral("Metropolis (1927)"), .isFilm = true}));
        QCOMPARE(cast->service, QStringLiteral("Cinemeta"));
        QCOMPARE(cast->year, 1927);
        QCOMPARE(cast->roles.at(1).actors.at(0).name, QStringLiteral("Alfred Abel"));

        // Films by ID; one from Japan is looked up at AniList.
        QVERIFY(find({.title = QStringLiteral("Metropolis"), .imdb = QStringLiteral("tt3"), .isFilm = true}));
        QCOMPARE(services.asked.size(), 1);
        QCOMPARE(cast->roles.size(), 2);
        QVERIFY(find({.title = QStringLiteral("Slime"), .imdb = QStringLiteral("tt4"), .isFilm = true, .episodes = 1}));
        QCOMPARE(cast->title, QStringLiteral("Suraimu"));
        // An extension's single episode can also belong to a series.
        services.answers.insert(QStringLiteral("anime Slime Season 2"), services.answers.value(QStringLiteral("anime Slime")));
        QVERIFY(find({.title = QStringLiteral("Slime Season 2"), .isFilm = true, .episodes = 1}));
        QCOMPARE(cast->title, QStringLiteral("Slime Season 2"));

        // Unknown is an answer, a broken service is none and is asked again.
        QVERIFY(find({.title = QStringLiteral("Nobody knows")}));
        QVERIFY(cast && cast->roles.isEmpty());
        services.isBroken = true;
        QVERIFY(find({.title = QStringLiteral("Dark"), .imdb = QStringLiteral("tt22")}));
        QVERIFY(!cast);
        services.isBroken = false;

        // One that is no longer wanted never answers.
        isAnswered = false;
        finder.find({.title = QStringLiteral("Dark"), .season = 3}, [&](const std::optional<Cast> &) { isAnswered = true; });
        finder.cancel();
        QTest::qWait(200);
        QVERIFY(!isAnswered);
    }

    void findsRelatedTitles()
    {
        FakeServices services;
        services.answers = {
            {QStringLiteral("anime Slime"), "{'data':{'Page':{'media':[{'id':5,'title':{'english':'Slime'},'format':'TV','episodes':24}]}}}"},
            {QStringLiteral("people 5"), "{'data':{'Media':{'title':{'english':'Slime'},'seasonYear':2018,'siteUrl':'https://a.example/5','relations':{'edges':["
                                         "{'relationType':'CHARACTER','node':{'id':1,'type':'ANIME','format':'ONA','title':{'romaji':'Party'}}},"
                                         "{'relationType':'SOURCE','node':{'id':2,'type':'MANGA','format':'MANGA','title':{'english':'Slime'},'siteUrl':'https://a.example/2'}},"
                                         "{'relationType':'SEQUEL','node':{'id':3,'type':'ANIME','format':'OVA','title':{'english':null,'romaji':'Slime OVA'},'startDate':{'year':2019}}},"
                                         "{'relationType':'SEQUEL','node':{'id':4,'type':'ANIME','format':'TV','title':{'english':'Slime 2'},'startDate':{'year':2021},'coverImage':{'large':'https://a.example/2.jpg'}}},"
                                         "{'relationType':'SEQUEL','node':{'id':6,'type':'ANIME','isAdult':true,'title':{'english':'Late'}}}]}}}}"},
        };
        AniListClient client({.address = QUrl(services.address()), .gapMs = 1});
        OnlineRelated finder(client, {});
        std::optional<Related> related;
        bool isAnswered = false;
        const auto find = [&](const IRelatedFinder::Query &query) {
            isAnswered = false;
            services.asked.clear();
            finder.find(query, [&](const std::optional<Related> &found) {
                related = found;
                isAnswered = true;
            });
            return QTest::qWaitFor([&] { return isAnswered; }, 5000);
        };
        QVERIFY(find({.title = QStringLiteral("Slime (Dub)"), .episodes = 24}));
        QVERIFY(related);
        QCOMPARE(related->title, QStringLiteral("Slime"));
        QStringList titles;
        for (const RelatedTitle &title : std::as_const(related->titles))
            titles.append(title.title);
        QCOMPARE(titles, (QStringList{QStringLiteral("Slime 2"), QStringLiteral("Slime OVA"), QStringLiteral("Slime"), QStringLiteral("Party")}));
        QCOMPARE(related->titles.at(0).picture, QStringLiteral("https://a.example/2.jpg"));
        QVERIFY(!related->titles.at(2).isAnime);
        // Known by now, also by its number.
        QVERIFY(find({.id = 5}));
        QVERIFY(services.asked.isEmpty());
        QCOMPARE(related->titles.size(), 4);
        // Unknown is an answer, a broken service is none.
        QVERIFY(find({.title = QStringLiteral("Nobody knows")}));
        QVERIFY(related && related->titles.isEmpty());
        services.isBroken = true;
        QVERIFY(find({.id = 7}));
        QVERIFY(!related);
    }

    void showsRelatedTitles()
    {
        JsonSettingsStore settings{QString()};
        FakeExtensionHost host;
        host.have.insert(QStringLiteral("1"), FakeExtensionHost::extension(QStringLiteral("1")));
        host.answers[QStringLiteral("getPopular")] = json("{'list': [{'name': 'A', 'link': '/a'}]}");
        host.answers[QStringLiteral("getDetail")] = json("{'name': 'Show', 'episodes': [{'name': 'S1 E1', 'url': '/1'}, {'name': 'S1 E2', 'url': '/2'}]}");
        ExtensionController extensions(host, settings);
        FakeRelated finder;
        RelatedController related(finder, &extensions);
        related.load(); // Nothing is open.
        QCOMPARE(related.state(), RelatedController::NotAsked);
        extensions.openSource(QStringLiteral("1"));
        host.flush();
        extensions.openItem(0);
        related.load();
        QVERIFY(!finder.done); // Waits for the details.
        host.flush();
        QVERIFY(finder.done);
        QCOMPARE(finder.asked.title, QStringLiteral("Show"));
        QCOMPARE(finder.asked.episodes, 2);
        finder.done(Related{QStringLiteral("Show"), 2018, {}, {{.id = 4, .title = QStringLiteral("Show 2"), .relation = QStringLiteral("SEQUEL"), .format = QStringLiteral("TV"), .year = 2021}}});
        QCOMPARE(related.state(), RelatedController::Found);
        QCOMPARE(related.title(), QStringLiteral("Show (2018)"));
        const QVariantMap row = related.titles().value(0).toMap();
        QCOMPARE(row[QStringLiteral("relation")].toString(), QStringLiteral("Sequel"));
        QCOMPARE(row[QStringLiteral("details")].toString(), QStringLiteral("TV series \u00b7 2021"));
        extensions.closeItem();
        QCOMPARE(related.state(), RelatedController::NotAsked);
        QVERIFY(related.titles().isEmpty());

        // What surely is no anime is not looked up.
        host.answers[QStringLiteral("getDetail")] = json("{'name': 'Show', 'mayBeAnime': false, 'episodes': [{'name': 'S1 E1', 'url': '/1'}]}");
        extensions.openItem(0);
        host.flush();
        finder.done = {};
        related.load();
        QVERIFY(!finder.done);
        QCOMPARE(related.state(), RelatedController::NothingFound);

        // For the library, by number.
        FakeRelated libraryFinder;
        RelatedController ofLibrary(libraryFinder);
        ofLibrary.load();
        ofLibrary.loadFor(5);
        QCOMPARE(libraryFinder.asked.id, 5);
        const auto answer = std::exchange(libraryFinder.done, {});
        ofLibrary.loadFor(5);
        QVERIFY(!libraryFinder.done);
        answer(std::nullopt);
        QCOMPARE(ofLibrary.state(), RelatedController::Failed);
        ofLibrary.loadFor(5); // Again after a failure.
        QVERIFY(libraryFinder.done);
    }

    void showsPeople()
    {
        JsonSettingsStore settings{QString()};
        FakeExtensionHost host;
        host.have.insert(QStringLiteral("1"), FakeExtensionHost::extension(QStringLiteral("1")));
        host.answers[QStringLiteral("getPopular")] = json("{'list': [{'name': 'A', 'link': '/a'}, {'name': 'B', 'link': '/b'}]}");
        host.answers[QStringLiteral("getDetail")] = json("{'name': 'Show', 'imdb': 'tt1', 'episodes': [{'name': 'S1 E1', 'url': '/1'}, {'name': 'S1 E2', 'url': '/2'}]}");
        ExtensionController extensions(host, settings);
        FakeCast finder;
        CastController cast(finder, settings, extensions);
        cast.load(); // Nothing is open.
        QCOMPARE(cast.state(), CastController::NotAsked);
        extensions.openSource(QStringLiteral("1"));
        host.flush();
        extensions.openItem(0);
        // Asks once the details are there, and once only.
        cast.load();
        QCOMPARE(cast.state(), CastController::Loading);
        QVERIFY(!finder.done);
        host.flush();
        QVERIFY(finder.done);
        QCOMPARE(finder.asked.title, QStringLiteral("Show"));
        QCOMPARE(finder.asked.imdb, QStringLiteral("tt1"));
        QCOMPARE(finder.asked.episodes, 2);
        QVERIFY(!finder.asked.isFilm);

        const auto actor = [](const char *name, const char *language) { return CastRole::Actor{QString::fromLatin1(name), QString::fromLatin1(language), QString::fromLatin1(name)}; };
        const Cast anime{QStringLiteral("Show"), 2018, QStringLiteral("AniList"), {},
                         {{QStringLiteral("Rimuru"), {}, true, true, {actor("J1", "Japanese"), actor("E1", "English"), actor("E2", "English")}},
                          {QStringLiteral("Shizu"), {}, false, true, {actor("E3", "English")}}}};
        finder.done(anime);
        QCOMPARE(cast.state(), CastController::Found);
        QCOMPARE(cast.title(), QStringLiteral("Show (2018)"));
        QCOMPARE(cast.languages().size(), 2);
        QCOMPARE(cast.languages().at(0).toMap()[QStringLiteral("value")].toString(), QStringLiteral("English"));
        const auto row = [&](int index, const char *key) { return cast.people().value(index).toMap()[QLatin1String(key)].toString(); };
        QCOMPARE(cast.language(), QStringLiteral("Japanese"));
        QCOMPARE(row(0, "title"), QStringLiteral("Rimuru"));
        QCOMPARE(row(0, "actor"), QStringLiteral("J1"));
        QCOMPARE(row(1, "actor"), QString());
        cast.setLanguage(QStringLiteral("English"));
        QCOMPARE(row(0, "actor"), QStringLiteral("E1, E2"));
        QCOMPARE(row(0, "actorPicture"), QStringLiteral("E1"));

        // Another title starts anew, with the same language.
        extensions.openItem(1);
        QCOMPARE(cast.state(), CastController::NotAsked);
        QVERIFY(cast.people().isEmpty());
        host.flush();
        cast.load();
        finder.done(std::nullopt);
        QCOMPARE(cast.state(), CastController::Failed);
        cast.load();
        finder.done(anime);
        QCOMPARE(cast.language(), QStringLiteral("English"));

        // Without languages, those who play come first.
        extensions.openItem(0);
        host.flush();
        cast.load();
        finder.done(Cast{QStringLiteral("Dark"), 0, QStringLiteral("TVmaze"), {},
                         {{QStringLiteral("Jonas"), {}, true, false, {actor("L", ""), actor("A", "")}}, {QStringLiteral("Y"), {}, false, true, {actor("X", "")}}, {{}, {}, true, false, {actor("Z", "")}}}});
        QVERIFY(cast.languages().isEmpty());
        QCOMPARE(cast.title(), QStringLiteral("Dark"));
        QCOMPARE(row(0, "title"), QStringLiteral("L, A"));
        QCOMPARE(row(0, "details"), QStringLiteral("as Jonas"));
        QCOMPARE(row(1, "details"), QStringLiteral("voice of Y"));
        QCOMPARE(row(2, "details"), QString());
        // Closing the title cancels.
        extensions.openItem(1);
        host.flush();
        cast.load();
        extensions.closeItem();
        QVERIFY(!finder.done);
    }
};

QTEST_GUILESS_MAIN(TestCast)
#include "tst_cast.moc"
