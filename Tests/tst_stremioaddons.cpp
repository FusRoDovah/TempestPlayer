#include "Controllers/ExtensionController.h"
#include "Controllers/StremioController.h"
#include "JsonSettingsStore.h"
#include "StremioAddons.h"
#include "Support/FakeExtensionHost.h"

#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTest>

using namespace tempest;

class TestStremioAddons : public QObject {
    Q_OBJECT

    /// With single quotes, for readability.
    static QByteArray json(const char *text) { return QByteArray(text).replace('\'', '"'); }

    /// Three addons: one for catalogs and details, one for streams and one for subtitles.
    QMap<QString, QByteArray> answers{
        {"https://cat.example/manifest.json",
         json("{'id': 'cat', 'name': 'Catalogs', 'version': '1.2', 'types': ['movie', 'series'], 'resources': ['catalog', 'meta'],"
              "'idPrefixes': ['tt'], 'catalogs': ["
              "{'type': 'movie', 'id': 'top', 'extra': [{'name': 'search'}, {'name': 'skip'}]},"
              "{'type': 'movie', 'id': 'genre', 'extraRequired': ['genre']},"
              "{'type': 'series', 'id': 'top', 'extraSupported': ['search']}]}")},
        {"https://str.example/key123/manifest.json",
         json("{'id': 'str', 'name': 'Streams', 'types': ['movie', 'series'],"
              "'resources': [{'name': 'stream', 'types': ['movie', 'series'], 'idPrefixes': ['tt']}], 'catalogs': []}")},
        {"https://sub.example/manifest.json",
         json("{'id': 'sub', 'name': 'Subs', 'types': ['movie', 'series'], 'resources': ['subtitles'], 'catalogs': []}")},
        {"https://cat.example/catalog/movie/top.json",
         json("{'metas': [{'id': 'tt1', 'type': 'movie', 'name': 'Film One', 'poster': 'https://p.example/1.jpg'},"
              "{'id': 'tt2', 'type': 'movie', 'name': 'Film Two'}]}")},
        {"https://cat.example/catalog/series/top.json", json("{'metas': [{'id': 'tt9', 'type': 'series', 'name': 'Show'}]}")},
        {"https://cat.example/catalog/movie/top/skip=2.json", json("{'metas': [{'id': 'tt3', 'type': 'movie', 'name': 'Film Three'}]}")},
        {"https://cat.example/catalog/movie/top/search=the%20film.json", json("{'metas': [{'id': 'tt1', 'type': 'movie', 'name': 'Film One'}]}")},
        {"https://cat.example/catalog/series/top/search=the%20film.json", json("{'metas': []}")},
        {"https://cat.example/meta/series/tt9.json",
         json("{'meta': {'id': 'tt9', 'type': 'series', 'name': 'Show', 'genres': ['Drama'], 'releaseInfo': '2020-', 'videos': ["
              "{'id': 'tt9:2:1', 'season': 2, 'episode': 1, 'title': 'Later'},"
              "{'id': 'tt9:0:1', 'season': 0, 'episode': 1, 'title': 'Extra'},"
              "{'id': 'tt9:1:2', 'season': 1, 'episode': 2, 'name': 'Second', 'released': '2020-01-02T00:00:00.000Z'},"
              "{'id': 'tt9:1:1', 'season': 1, 'episode': 1, 'title': 'Pilot'}]}}")},
        {"https://list.example/manifest.json",
         json("{'id': 'list', 'name': 'Lists', 'types': ['series'], 'idPrefixes': ['tt'], 'resources': ['catalog', 'stream'],"
              "'catalogs': [{'type': 'series', 'id': 'new'}]}")},
        {"https://list.example/catalog/series/new.json",
         json("{'metas': [{'id': 'tt9', 'type': 'series', 'name': 'Show'}, {'id': 'kitsu:5', 'type': 'series', 'name': 'Anime'}]}")},
        {"https://v3-cinemeta.strem.io/meta/series/tt9.json",
         json("{'meta': {'id': 'tt9', 'type': 'series', 'name': 'Show', 'videos': [{'id': 'tt9:1:1', 'season': 1, 'episode': 1, 'name': 'Pilot'}]}}")},
        {"https://v3-cinemeta.strem.io/catalog/series/top/search=show.json", json("{'metas': [{'id': 'tt9', 'type': 'series', 'name': 'Show'}]}")},
        {"https://list.example/stream/series/tt9%3A1%3A1.json", json("{'streams': [{'url': 'https://cdn.example/b.mp4', 'name': 'Lists'}]}")},
        {"https://cat.example/meta/movie/tt1.json", json("{'meta': {'id': 'tt1', 'type': 'movie', 'name': 'Film One', 'description': 'About it.'}}")},
        {"https://str.example/key123/stream/series/tt9%3A1%3A1.json",
         json("{'streams': [{'url': 'https://cdn.example/a.m3u8', 'name': 'Streams\\n1080p', 'description': 'A file\\n👤 12 💾 4.2 GB',"
              "'behaviorHints': {'proxyHeaders': {'request': {'Referer': 'https://site.example/'}}},"
              "'subtitles': [{'url': 'https://s.example/own.srt', 'lang': 'ger'}]},"
              "{'infoHash': 'abc', 'name': 'Torrent'}, {'ytId': 'xyz'}, {'externalUrl': 'https://x.example'}]}")},
        {"https://sub.example/subtitles/series/tt9%3A1%3A1.json",
         json("{'subtitles': [{'url': 'https://s.example/1.srt', 'lang': 'eng'}, {'url': 'https://s.example/2.srt', 'lang': 'eng'},"
              "{'url': 'https://s.example/own.srt', 'lang': 'ger'}]}")},
    };
    QStringList asked;

    StremioAddons::Fetch fetch()
    {
        return [this](const QUrl &address, StremioAddons::Downloaded done) {
            const QString text = address.toString(QUrl::FullyEncoded);
            asked.append(text);
            if (answers.contains(text))
                done(answers.value(text), {});
            else
                done({}, QStringLiteral("404 for ") + text);
        };
    }

    static void install(StremioAddons &addons, const QString &address)
    {
        bool done = false;
        addons.fetchIndex(QUrl(address), [&](const ExtensionIndex &index, const QString &error) {
            QVERIFY2(error.isEmpty(), qPrintable(error));
            QCOMPARE(index.extensions.size(), 1);
            addons.install(index.extensions.first(), [&](const QString &) { done = true; });
        });
        QTRY_VERIFY(done);
    }

    static std::pair<QJsonValue, QString> call(StremioAddons &addons, const QString &id, const QString &method, const QJsonArray &arguments)
    {
        std::optional<std::pair<QJsonValue, QString>> answer;
        addons.call(id, method, arguments, [&](const QJsonValue &result, const QString &error) { answer = {result, error}; });
        [&] { QTRY_VERIFY(answer.has_value()); }();
        return answer.value_or(std::pair<QJsonValue, QString>{});
    }

private slots:
    void readsManifests()
    {
        const QUrl address(QStringLiteral("https://a.example/x/manifest.json"));
        const auto addon = StremioAddons::readManifest(json("{'id': 'a', 'name': 'A', 'version': '1', 'resources': ['stream'], 'types': ['movie'],"
                                                            "'behaviorHints': {'adult': true}}"), address);
        QVERIFY(addon);
        QVERIFY(isStremioAddon(addon->id));
        QCOMPARE(addon->website, QStringLiteral("https://a.example/x"));
        QVERIFY(addon->adult);
        QString error;
        QVERIFY(!StremioAddons::readManifest(json("{'id': 'a', 'name': 'A', 'resources': []}"), address, &error));
        QVERIFY(!error.isEmpty());
        QVERIFY(!StremioAddons::readManifest(json("{'id': 'a', 'name': 'A', 'resources': ['stream'], 'behaviorHints': {'configurationRequired': true}}"),
                                             address, &error));
        QVERIFY(error.contains(u"set up"));
    }

    void knowsWhatAddonsProvide()
    {
        const QJsonObject manifest = QJsonDocument::fromJson(json("{'types': ['movie'], 'idPrefixes': ['tt'], 'resources': ['meta',"
                                                                  "{'name': 'stream', 'types': ['series'], 'idPrefixes': ['kitsu:']}]}")).object();
        QVERIFY(StremioAddons::provides(manifest, QStringLiteral("meta"), QStringLiteral("movie"), QStringLiteral("tt1")));
        QVERIFY(!StremioAddons::provides(manifest, QStringLiteral("meta"), QStringLiteral("movie"), QStringLiteral("kitsu:1")));
        QVERIFY(!StremioAddons::provides(manifest, QStringLiteral("meta"), QStringLiteral("series"), QStringLiteral("tt1")));
        QVERIFY(StremioAddons::provides(manifest, QStringLiteral("stream"), QStringLiteral("series"), QStringLiteral("kitsu:1")));
        QVERIFY(!StremioAddons::provides(manifest, QStringLiteral("subtitles"), QStringLiteral("movie"), QStringLiteral("tt1")));
    }

    void recognizesAddresses()
    {
        const auto read = [](const char *text) { return StremioController::manifestAddress(QString::fromLatin1(text)).value_or(QUrl()).toString(); };
        QCOMPARE(read("https://a.example/manifest.json"), QStringLiteral("https://a.example/manifest.json"));
        QCOMPARE(read("stremio://a.example/key/manifest.json"), QStringLiteral("https://a.example/key/manifest.json"));
        QCOMPARE(read(" a.example/key/ "), QStringLiteral("https://a.example/key/manifest.json"));
        QCOMPARE(read(""), QString());
        QCOMPARE(read("ftp://a.example"), QString());
    }

    void listsAndPlays()
    {
        QTemporaryDir folder;
        const QString catalogs = kStremioPrefix;
        {
            StremioAddons addons(folder.path(), fetch());
            install(addons, QStringLiteral("https://cat.example/manifest.json"));
            install(addons, QStringLiteral("https://str.example/key123/manifest.json"));
            install(addons, QStringLiteral("https://sub.example/manifest.json"));
            QCOMPARE(addons.installed().size(), 3);
        }
        // Kept, in their order.
        StremioAddons addons(folder.path(), fetch());
        QCOMPARE(addons.installed().size(), 3);
        const QString id = addons.installed().at(0).id;
        QCOMPARE(addons.installed().at(1).name, QStringLiteral("Streams"));

        // The first catalog of each type without required extras, mixed.
        auto [popular, error] = call(addons, id, QStringLiteral("getPopular"), {1});
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QStringList names;
        for (const QJsonValue &entry : popular[u"list"].toArray())
            names.append(entry[u"name"].toString());
        QCOMPARE(names, (QStringList{"Film One", "Show", "Film Two"}));
        QCOMPARE(popular[u"list"][0][u"link"].toString(), QStringLiteral("movie/tt1"));
        QVERIFY(popular[u"hasNextPage"].toBool());
        // Only catalogs that can skip have more, by as many as their first page.
        auto [more, moreError] = call(addons, id, QStringLiteral("getPopular"), {2});
        QCOMPARE(more[u"list"].toArray().size(), 1);
        QCOMPARE(more[u"list"][0][u"name"].toString(), QStringLiteral("Film Three"));
        auto [found, searchError] = call(addons, id, QStringLiteral("search"), {QStringLiteral("the film"), 1, QJsonArray()});
        QVERIFY2(searchError.isEmpty(), qPrintable(searchError));
        QCOMPARE(found[u"list"].toArray().size(), 1);

        // Episodes by season, specials last.
        auto [show, showError] = call(addons, id, QStringLiteral("getDetail"), {QStringLiteral("series/tt9")});
        QVERIFY2(showError.isEmpty(), qPrintable(showError));
        QStringList episodes;
        for (const QJsonValue &entry : show[u"episodes"].toArray())
            episodes.append(entry[u"name"].toString());
        QCOMPARE(episodes, (QStringList{"S1 E1 · Pilot", "S1 E2 · Second", "S2 E1 · Later", "Special 1 · Extra"}));
        QCOMPARE(show[u"episodes"][0][u"url"].toString(), QStringLiteral("series/tt9:1:1"));
        QVERIFY(show[u"episodes"][1][u"dateUpload"].toString().toLongLong() > 0);
        QCOMPARE(show[u"genre"].toArray().first().toString(), QStringLiteral("Drama"));
        QCOMPARE(show[u"imdb"].toString(), QStringLiteral("tt9"));
        QVERIFY(!show[u"isFilm"].toBool(true));
        QVERIFY(!show[u"mayBeAnime"].toBool(true)); // A drama.
        // A film is its only episode.
        auto [film, filmError] = call(addons, id, QStringLiteral("getDetail"), {QStringLiteral("movie/tt1")});
        QCOMPARE(film[u"episodes"].toArray().size(), 1);
        QVERIFY(film[u"isFilm"].toBool());
        QCOMPARE(film[u"episodes"][0][u"url"].toString(), QStringLiteral("movie/tt1"));
        // One no addon has details of shows what its catalog said.
        auto [listed, listedError] = call(addons, id, QStringLiteral("getDetail"), {QStringLiteral("movie/tt2")});
        QVERIFY2(listedError.isEmpty(), qPrintable(listedError));
        QCOMPARE(listed[u"name"].toString(), QStringLiteral("Film Two"));

        // Streams of every addon, with the subtitles of the subtitle addons.
        auto [streams, streamsError] = call(addons, id, QStringLiteral("getVideoList"), {QStringLiteral("series/tt9:1:1")});
        QVERIFY2(streamsError.isEmpty(), qPrintable(streamsError));
        const QJsonArray list = streams.toArray();
        QCOMPARE(list.size(), 2); // Not the YouTube video and the link.
        QCOMPARE(list[0][u"url"].toString(), QStringLiteral("https://cdn.example/a.m3u8"));
        QCOMPARE(list[0][u"quality"].toString(), QStringLiteral("Streams 1080p · A file · 4.2 GB"));
        QCOMPARE(list[0][u"headers"][u"Referer"].toString(), QStringLiteral("https://site.example/"));
        QStringList labels;
        for (const QJsonValue &track : list[0][u"subtitles"].toArray())
            labels.append(track[u"label"].toString());
        QCOMPARE(labels, (QStringList{"German", "English", "English 2"}));
        QVERIFY(list[1][u"url"].toString().startsWith(u"magnet:")); // A torrent, which the player says it cannot play.

        // Nothing for what no addon streams.
        auto [none, noneError] = call(addons, id, QStringLiteral("getVideoList"), {QStringLiteral("movie/kitsu:1")});
        QVERIFY(!noneError.isEmpty());
        // Keys in addresses stay out of the shown details.
        StremioController controller(addons);
        QCOMPARE(controller.addons().at(1).toMap().value(QStringLiteral("address")).toString(), QStringLiteral("str.example"));
        QCOMPARE(controller.addons().at(0).toMap().value(QStringLiteral("provides")).toStringList(), (QStringList{"Catalogs", "Details"}));
    }

    void asksCinemetaForEpisodes()
    {
        // Like many stream addons: a catalog and streams, but no details.
        StremioAddons addons({}, fetch());
        install(addons, QStringLiteral("https://list.example/manifest.json"));
        const QString id = addons.installed().at(0).id;
        // It cannot search: Cinemeta does, for its type only.
        auto [found, searchError] = call(addons, id, QStringLiteral("search"), {QStringLiteral("show"), 1, QJsonArray()});
        QVERIFY2(searchError.isEmpty(), qPrintable(searchError));
        QCOMPARE(found[u"list"].toArray().size(), 1);
        QVERIFY(!asked.contains(QStringLiteral("https://v3-cinemeta.strem.io/catalog/movie/top/search=show.json")));
        call(addons, id, QStringLiteral("getPopular"), {1});
        auto [show, error] = call(addons, id, QStringLiteral("getDetail"), {QStringLiteral("series/tt9")});
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(show[u"episodes"].toArray().size(), 1);
        QCOMPARE(show[u"episodes"][0][u"url"].toString(), QStringLiteral("series/tt9:1:1"));
        auto [streams, streamsError] = call(addons, id, QStringLiteral("getVideoList"), {QStringLiteral("series/tt9:1:1")});
        QCOMPARE(streams.toArray().size(), 1);
        // Not an IMDb title: what the catalog said, but no episodes to pretend.
        auto [anime, animeError] = call(addons, id, QStringLiteral("getDetail"), {QStringLiteral("series/kitsu:5")});
        QCOMPARE(anime[u"name"].toString(), QStringLiteral("Anime"));
        QCOMPARE(anime[u"imdb"].toString(), QString());
        QVERIFY(anime[u"episodes"].toArray().isEmpty());
        QVERIFY(!animeError.isEmpty());
    }

    void tellsWhatIsNoAnime()
    {
        // As Cinemeta answered in December 2026.
        const auto may = [](const char *id, const QStringList &genres, const char *country) {
            return StremioAddons::mayBeAnime(QString::fromLatin1(id), genres, QString::fromLatin1(country));
        };
        const QString animation = QStringLiteral("Animation");
        QVERIFY(!may("tt0412142", {QStringLiteral("Drama")}, "United States")); // House
        QVERIFY(!may("tt4154796", {QStringLiteral("Action"), QStringLiteral("Sci-Fi")}, "United States"));
        QVERIFY(!may("tt11737520", {QStringLiteral("Action")}, "United Kingdom, United States, South Africa, Japan")); // One Piece with actors
        QVERIFY(!may("tt2861424", {animation}, "United States")); // Rick and Morty
        QVERIFY(!may("tt0417299", {animation}, "United States, South Korea")); // Avatar
        QVERIFY(may("tt0388629", {animation}, "Japan"));
        QVERIFY(may("tt21209876", {animation}, "Japan, South Korea"));
        QVERIFY(may("tt14976292", {animation}, "Japan, China")); // Link Click
        QVERIFY(may("tt8948436", {animation}, "China")); // Soul Land
        QVERIFY(may("tt22297722", {animation}, "South Korea")); // Lookism
        QVERIFY(!may("tt10732794", {QStringLiteral("Action")}, "China")); // The King's Avatar with actors
        // Kept when in doubt.
        QVERIFY(may("tt1", {}, ""));
        QVERIFY(may("tt1", {QStringLiteral("Animaci\u00f3n")}, ""));
        QVERIFY(may("kitsu:5", {QStringLiteral("Drama")}, ""));
    }

    void browsesThroughTheExtensionPages()
    {
        JsonSettingsStore settings{QString()};
        FakeExtensionHost extensions;
        StremioAddons addons({}, fetch());
        install(addons, QStringLiteral("https://cat.example/manifest.json"));
        install(addons, QStringLiteral("https://str.example/key123/manifest.json"));
        ExtensionController controller(extensions, settings, &addons);
        // Only the addon with catalogs is a source.
        QCOMPARE(controller.sources().size(), 1);
        const QString id = controller.sources().at(0).toMap().value(QStringLiteral("value")).toString();
        controller.openSource(id);
        QTRY_COMPARE(controller.results()->rowCount(), 3);
        controller.openItem(1); // The show.
        QTRY_COMPARE(controller.episodes().size(), 4);
        controller.openEpisode(0);
        QTRY_VERIFY(!controller.areStreamsLoading());
        QCOMPARE(controller.streams().size(), 1); // The torrent is left out.
        bool mayBeAnime = true;
        connect(&controller, &ExtensionController::playRequested, this, [&](const StreamRequest &stream) { mayBeAnime = stream.episode.mayBeAnime; });
        controller.play(0);
        QVERIFY(!mayBeAnime);
        controller.toggleFavorite();
        QCOMPARE(controller.favorites().size(), 1);
        QVERIFY(controller.favorites().at(0).toMap().value(QStringLiteral("available")).toBool());
        // Removed, it is gone from the catalog, but its favorites stay.
        StremioController stremio(addons);
        connect(&stremio, &StremioController::addonsChanged, &controller, &ExtensionController::addonsChanged);
        stremio.remove(id);
        QCOMPARE(controller.sourceId(), QString());
        QCOMPARE(controller.sources().size(), 0);
        QVERIFY(!controller.favorites().at(0).toMap().value(QStringLiteral("available")).toBool());
    }
};

QTEST_MAIN(TestStremioAddons)
#include "tst_stremioaddons.moc"
