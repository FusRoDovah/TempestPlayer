#include "Controllers/ExtensionController.h"
#include "JsonSettingsStore.h"
#include "Support/FakeExtensionHost.h"

#include <QJsonDocument>
#include <QSignalSpy>
#include <QTest>

using namespace tempest;

class TestExtensionController : public QObject {
    Q_OBJECT

    /// With single quotes, for readability.
    static QJsonValue json(const char *text) { return QJsonDocument::fromJson('[' + QByteArray(text).replace('\'', '"') + ']').array().at(0); }
    static QVariantMap row(const QVariantList &list, int index) { return list.value(index).toMap(); }

private slots:
    void recognizesRepositories()
    {
        const auto read = [](const char *text) {
            return ExtensionController::repositoryFrom(QString::fromLatin1(text)).value_or(QUrl()).toString();
        };
        QCOMPARE(read(" https://a.example/index.json "), QStringLiteral("https://a.example/index.json"));
        QCOMPARE(read("a.example/index.json"), QStringLiteral("https://a.example/index.json"));
        QCOMPARE(read("mangayomi://add-repo?repo_name=x&manga_url=https://a.example/m.json&anime_url=https%3A%2F%2Fa.example%2Fa.json"),
                 QStringLiteral("https://a.example/a.json"));
        for (const char *file : {"C:\\My files\\100% #1.json", "\"C:\\My files\\100% #1.json\"", "file:///C:/My%20files/100%25%20%231.json"})
            QCOMPARE(QUrl(read(file)).toLocalFile(), QStringLiteral("C:/My files/100% #1.json"));
        for (const char *wrong : {"", "hello", "https://a.example", "file:///", "mangayomi://add-repo?anime_url=file:///C:/x.json", "mangayomi://add-repo?manga_url=https://a.example/m.json"})
            QCOMPARE(read(wrong), QString());
    }

    void comparesVersions()
    {
        QVERIFY(ExtensionController::isNewer(QStringLiteral("0.1.10"), QStringLiteral("0.1.9")));
        QVERIFY(!ExtensionController::isNewer(QStringLiteral("1.0"), QStringLiteral("1.0.0")));
        QVERIFY(!ExtensionController::isNewer(QStringLiteral("1.0"), QStringLiteral("1.1")));
    }

    void namesRepositories()
    {
        const auto title = [](const char *address) { return ExtensionController::repositoryTitle(QUrl(QString::fromLatin1(address))); };
        QCOMPARE(title("https://raw.githubusercontent.com/Swakshan/mangayomi-swak-extensions/refs/heads/main/anime_index.json"),
                 QStringLiteral("Swakshan/mangayomi-swak-extensions"));
        QCOMPARE(title("https://cdn.jsdelivr.net/gh/someone/repo@main/index.json"), QStringLiteral("someone/repo"));
        QCOMPARE(title("https://example.com/ext/index.json"), QStringLiteral("example.com/ext"));
    }

    void managesExtensions()
    {
        JsonSettingsStore settings{QString()};
        FakeExtensionHost host;
        const QString address = QStringLiteral("https://a.example/index.json");
        host.have.insert(QStringLiteral("2"), FakeExtensionHost::extension(QStringLiteral("2"), QStringLiteral("1.9")));
        host.indexes.insert(QUrl(address), {{FakeExtensionHost::extension(QStringLiteral("1")), FakeExtensionHost::extension(QStringLiteral("2"), QStringLiteral("1.10"))}, 7});
        {
            ExtensionController extensions(host, settings);
            QCOMPARE(extensions.extensions().size(), 1);
            QVERIFY(!extensions.addRepository(QStringLiteral("nonsense")));
            QVERIFY(extensions.addRepository(address));
            QCOMPARE(row(extensions.repositories(), 0)[QStringLiteral("unsupported")].toInt(), 7);
            // By name; the installed one has an update.
            QCOMPARE(extensions.extensions().size(), 2);
            QVERIFY(!row(extensions.extensions(), 0)[QStringLiteral("installed")].toBool());
            QCOMPARE(row(extensions.extensions(), 1)[QStringLiteral("update")].toString(), QStringLiteral("1.10"));
            QCOMPARE(extensions.installed().size(), 1);
            QCOMPARE(row(extensions.installed(), 0)[QStringLiteral("update")].toString(), QStringLiteral("1.10"));
            extensions.install(QStringLiteral("2"));
            QCOMPARE(row(extensions.installed(), 0)[QStringLiteral("update")].toString(), QString());
            extensions.install(QStringLiteral("1"));
            QCOMPARE(extensions.installedCount(), 2);
            extensions.setSearchText(QStringLiteral("extension 1"));
            QCOMPARE(extensions.extensions().size(), 1);
            extensions.setSearchText({});
            QCOMPARE(row(extensions.repositories(), 0)[QStringLiteral("title")].toString(), QStringLiteral("a.example"));
            QCOMPARE(row(extensions.repositories(), 0)[QStringLiteral("count")].toInt(), 2);
            QCOMPARE(row(extensions.repositories(), 0)[QStringLiteral("installed")].toInt(), 2);
            extensions.setRepositoryFilter(address);
            QCOMPARE(extensions.extensions().size(), 2);
            extensions.setRepositoryFilter(QStringLiteral("own"));
            QVERIFY(extensions.extensions().isEmpty());
            extensions.setRepositoryFilter(QStringLiteral("https://unknown.example/"));
            QCOMPARE(extensions.repositoryFilter(), QString());
            extensions.setRepositoryFilter(address);
            extensions.removeRepository(address);
            QCOMPARE(extensions.repositoryFilter(), QString());
            QVERIFY(extensions.addRepository(address));
        }
        ExtensionController again(host, settings);
        QCOMPARE(again.repositories().size(), 1);
        again.removeRepository(address);
        QVERIFY(again.repositories().isEmpty());
        QCOMPARE(again.installedCount(), 2);
        again.remove(QStringLiteral("1"));
        QCOMPARE(again.installedCount(), 1);
        again.addRepository(QStringLiteral("https://b.example/gone.json"));
        QCOMPARE(row(again.repositories(), 0)[QStringLiteral("error")].toString(), QStringLiteral("Not found"));
    }

    void filtersExtensions()
    {
        JsonSettingsStore settings{QString()};
        FakeExtensionHost host;
        const QString address = QStringLiteral("https://a.example/index.json");
        auto english = FakeExtensionHost::extension(QStringLiteral("1"));
        auto adult = FakeExtensionHost::extension(QStringLiteral("2"));
        adult.adult = true;
        auto japanese = FakeExtensionHost::extension(QStringLiteral("3"));
        japanese.language = QStringLiteral("ja");
        auto every = FakeExtensionHost::extension(QStringLiteral("4"));
        every.language = QStringLiteral("all");
        host.indexes.insert(QUrl(address), {{japanese, english, adult, every}, 0});
        host.have.insert(QStringLiteral("2"), adult);
        {
            ExtensionController extensions(host, settings);
            extensions.addRepository(address);
            extensions.setRepositoryFilter(address);
            // Adult ones are hidden at first, also in the catalog, but stay installed.
            QCOMPARE(extensions.extensions().size(), 3);
            QCOMPARE(row(extensions.extensions(), 0)[QStringLiteral("id")].toString(), QStringLiteral("3")); // In the repository's order.
            QCOMPARE(extensions.hiddenCount(), 1);
            QCOMPARE(extensions.installed().size(), 1);
            QVERIFY(extensions.sources().isEmpty());
            extensions.openSource(QStringLiteral("2"));
            QCOMPARE(extensions.sourceId(), QString());
            extensions.setShowAdult(true);
            QCOMPARE(extensions.extensions().size(), 4);
            QCOMPARE(extensions.sources().size(), 1);
            // Languages: "all" always passes; searching also finds the language's name.
            QCOMPARE(extensions.availableLanguages().size(), 2);
            extensions.setLanguages({QStringLiteral(" JA "), QStringLiteral("all")});
            QCOMPARE(extensions.languages(), QStringList{QStringLiteral("ja")});
            QCOMPARE(extensions.extensions().size(), 2);
            QCOMPARE(extensions.hiddenCount(), 2);
            extensions.setSearchText(QStringLiteral("japanese"));
            QCOMPARE(extensions.extensions().size(), 1);
        }
        // Kept.
        ExtensionController again(host, settings);
        QVERIFY(again.showAdult());
        QCOMPARE(again.languages(), QStringList{QStringLiteral("ja")});
        QCOMPARE(ExtensionController::languageName(QStringLiteral("xx-unknown")), QStringLiteral("XX-UNKNOWN"));
        // Switched off, the plugin offers no sources to the catalog.
        again.setMangayomiOn(false);
        QVERIFY(again.sources().isEmpty());
        again.openSource(QStringLiteral("2"));
        QCOMPARE(again.sourceId(), QString());
        QCOMPARE(again.installedCount(), 1);
        again.setMangayomiOn(true);
        again.openSource(QStringLiteral("2"));
        QCOMPARE(again.sourceId(), QStringLiteral("2"));
    }

    void writesExtensions()
    {
        JsonSettingsStore settings{QString()};
        FakeExtensionHost host;
        host.have.insert(QStringLiteral("2"), FakeExtensionHost::extension(QStringLiteral("2")));
        ExtensionController extensions(host, settings);
        QVariantMap draft = extensions.draft({});
        QVERIFY(draft[QStringLiteral("script")].toString().contains(u"class DefaultExtension"));
        QCOMPARE(extensions.saveDraft(draft), QString()); // No name.
        QCOMPARE(extensions.draftState(), ExtensionController::DraftFails);
        draft[QStringLiteral("name")] = QStringLiteral(" Mine ");
        const QString id = extensions.saveDraft(draft);
        QVERIFY(id.toLongLong() > 0);
        QCOMPARE(extensions.draftState(), ExtensionController::DraftTesting);
        host.flush();
        QCOMPARE(extensions.draftState(), ExtensionController::DraftFails);
        QVERIFY(extensions.draftResult().contains(u"not implemented"));

        host.answers[QStringLiteral("getPopular")] = json("{'list': [{'name': 'Film', 'link': '/f'}]}");
        draft = extensions.draft(id);
        QCOMPARE(draft[QStringLiteral("name")].toString(), QStringLiteral("Mine"));
        draft[QStringLiteral("script")] = QStringLiteral("// New");
        QCOMPARE(extensions.saveDraft(draft), id);
        host.flush();
        QCOMPARE(extensions.draftState(), ExtensionController::DraftWorks);
        QCOMPARE(host.scripts.value(id), QStringLiteral("// New"));
        QCOMPARE(extensions.installedCount(), 2);
        // Those of others are not overwritten.
        QVERIFY(extensions.saveDraft(extensions.draft(QStringLiteral("2"))).isEmpty());
    }

    void findsAndPlays()
    {
        JsonSettingsStore settings{QString()};
        FakeExtensionHost host;
        host.have.insert(QStringLiteral("1"), FakeExtensionHost::extension(QStringLiteral("1")));
        ExtensionController extensions(host, settings);
        QSignalSpy played(&extensions, &ExtensionController::playRequested);

        host.answers[QStringLiteral("supportsLatest")] = true;
        host.answers[QStringLiteral("getPopular")] = json(
            "{'list': [{'name': 'Film', 'link': '/f', 'imageUrl': 'https://a.example/f.jpg'}, {'name': 'Show', 'link': '/s', 'imageUrl': 'file:///c:/x.png'}, {'name': 'No link'}], 'hasNextPage': true}");
        extensions.openSource(QStringLiteral("1"));
        QVERIFY(extensions.isLoading());
        host.flush();
        QVERIFY(extensions.hasLatest());
        QAbstractItemModel *results = extensions.results();
        QCOMPARE(results->rowCount(), 2);
        QCOMPARE(results->index(0, 0).data(results->roleNames().key("cover")).toString(), QStringLiteral("https://a.example/f.jpg"));
        QCOMPARE(results->index(1, 0).data(results->roleNames().key("cover")).toString(), QString()); // No files.
        // The same page again ends the list.
        extensions.loadMore();
        QCOMPARE(host.lastArguments, QJsonArray{2});
        host.flush();
        QCOMPARE(results->rowCount(), 2);
        host.calls.clear();
        extensions.loadMore();
        QVERIFY(host.calls.isEmpty());

        // A series
        host.answers[QStringLiteral("getDetail")] = json(
            "{'description': 'About', 'genre': ['A', 'B'], 'status': 1, 'episodes': [{'name': 'Episode 1', 'url': '/s/1', 'dateUpload': '1700000000000'}, {'name': 'Episode 2', 'url': '/s/2'}, {'name': 'Broken'}]}");
        extensions.openItem(1);
        QVERIFY(extensions.item().toMap()[QStringLiteral("loading")].toBool());
        host.flush();
        QCOMPARE(host.lastArguments, QJsonArray{QStringLiteral("/s")});
        const QVariantMap item = extensions.item().toMap();
        QCOMPARE(item[QStringLiteral("title")].toString(), QStringLiteral("Show"));
        QCOMPARE(item[QStringLiteral("status")].toString(), QStringLiteral("Completed"));
        QCOMPARE(extensions.episodes().size(), 2);
        QCOMPARE(extensions.episode(), -1);

        host.answers[QStringLiteral("getVideoList")] = json(
            "[{'url': 'magnet:?xt=1', 'quality': 'Torrent'},"
            "{'url': 'https://cdn.example/1.m3u8', 'quality': '1080p', 'headers': {'Referer': 'https://a.example/'},"
            "'subtitles': [{'file': 'https://cdn.example/en.vtt', 'label': 'English'}, {'file': 'C:/secret.txt', 'label': 'Bad'},"
            "{'file': '1\\n00:00:01,000 --> 00:00:02,000\\nHello\\n2\\n00:00:03,000 --> 00:00:04,000\\nYou\\n', 'label': 'Decoded'}]}]");
        extensions.openEpisode(1);
        QVERIFY(extensions.areStreamsLoading());
        host.flush();
        QCOMPARE(extensions.streams().size(), 1);
        extensions.play(0);
        QCOMPARE(played.size(), 1);
        const StreamRequest stream = played[0][0].value<StreamRequest>();
        QCOMPARE(stream.source, QUrl(QStringLiteral("https://cdn.example/1.m3u8")));
        QCOMPARE(stream.title, QStringLiteral("Show - Episode 2"));
        QCOMPARE(stream.headers.value(QStringLiteral("Referer")), QStringLiteral("https://a.example/"));
        QCOMPARE(stream.subtitles.size(), 2);
        QCOMPARE(stream.subtitles[1].text, QStringLiteral("1\n00:00:01,000 --> 00:00:02,000\nHello\n\n2\n00:00:03,000 --> 00:00:04,000\nYou"));
        QVERIFY(stream.subtitles[1].source.isEmpty());
        QCOMPARE(stream.subtitle, 0); // English, if Windows speaks no language offered here.
        extensions.rememberSubtitle(QStringLiteral("Decoded"));
        extensions.play(0);
        QCOMPARE(played.last()[0].value<StreamRequest>().subtitle, 1);
        extensions.rememberSubtitle(QString());
        extensions.play(0);
        QCOMPARE(played.last()[0].value<StreamRequest>().subtitle, -1);
        extensions.rememberSubtitle(QStringLiteral("Unknown")); // Of a file, not of this stream.
        extensions.play(0);
        QCOMPARE(played.last()[0].value<StreamRequest>().subtitle, -1);
        played.remove(1, played.size() - 1);
        QCOMPARE(stream.episode, (StreamedEpisode{QStringLiteral("Show"), 0, 2, 2}));

        host.answers[QStringLiteral("getVideoList")] = json("[{'url': 'magnet:?xt=1', 'quality': 'Torrent'}]");
        extensions.openEpisode(0);
        host.flush();
        QVERIFY(extensions.streams().isEmpty());
        QVERIFY(extensions.streamsError().contains(u"torrent"));

        // Answers that come too late are ignored.
        extensions.openEpisode(0);
        extensions.closeItem();
        host.flush();
        QVERIFY(extensions.item().isNull());
        QVERIFY(extensions.streamsError().isEmpty());

        // A film has one entry, which opens by itself.
        host.answers[QStringLiteral("getDetail")] = json("{'chapters': [{'name': 'Watch', 'url': '/f/1'}]}");
        host.answers[QStringLiteral("getVideoList")] = json("[{'url': 'https://cdn.example/f.mp4', 'quality': '720p'}]");
        extensions.openItem(0);
        host.flush();
        extensions.play(0);
        QCOMPARE(played[1][0].value<StreamRequest>().title, QStringLiteral("Film"));
        QCOMPARE(played[1][0].value<StreamRequest>().episode.number, 1);

        host.answers[QStringLiteral("search")] = json("{'list': [], 'hasNextPage': false}");
        extensions.show(ExtensionController::Search, QStringLiteral(" slime "));
        QCOMPARE(host.lastArguments, (QJsonArray{QStringLiteral("slime"), 1, QJsonArray()}));
        host.flush();
        QCOMPARE(results->rowCount(), 0);
        host.answers.remove(QStringLiteral("getPopular"));
        extensions.show(ExtensionController::Popular);
        host.flush();
        QCOMPARE(extensions.resultsError(), QStringLiteral("not implemented"));
    }

    void keepsTitlesAcrossPlugins()
    {
        JsonSettingsStore settings{QString()};
        FakeExtensionHost host;
        host.have.insert(QStringLiteral("1"), FakeExtensionHost::extension(QStringLiteral("1")));
        host.have.insert(QStringLiteral("2"), FakeExtensionHost::extension(QStringLiteral("2")));
        host.answers[QStringLiteral("getPopular")] = json("{'list': [{'name': 'Show', 'link': '/s', 'imageUrl': 'https://a.example/s.jpg'}]}");
        // Newest first, as many sites list them.
        host.answers[QStringLiteral("getDetail")] = json(
            "{'episodes': [{'name': 'Episode 3', 'url': '/s/3'}, {'name': 'Episode 2', 'url': '/s/2'}, {'name': 'Episode 1', 'url': '/s/1'}]}");
        host.answers[QStringLiteral("getVideoList")] = json("[{'url': 'https://cdn.example/s.m3u8', 'quality': '1080p'}]");
        {
            ExtensionController extensions(host, settings);
            QSignalSpy notices(&extensions, &ExtensionController::notice);
            extensions.openSource(QStringLiteral("1"));
            host.flush();
            extensions.openItem(0);
            host.flush();
            QVERIFY(!extensions.isFavorite());
            extensions.toggleFavorite();
            QVERIFY(extensions.isFavorite());
            QCOMPARE(row(extensions.favorites(), 0)[QStringLiteral("cover")].toString(), QStringLiteral("https://a.example/s.jpg"));

            // Playing an episode keeps the series; seeing it to the end marks it.
            // The list starts with the first one.
            QCOMPARE(row(extensions.episodes(), 0)[QStringLiteral("title")].toString(), QStringLiteral("Episode 1"));
            extensions.openEpisode(0);
            host.flush();
            extensions.play(0);
            QCOMPARE(extensions.watching().size(), 1);
            QVariantMap watching = row(extensions.watching(), 0);
            QCOMPARE(watching[QStringLiteral("episode")].toString(), QStringLiteral("Episode 1"));
            QCOMPARE(watching[QStringLiteral("sourceName")].toString(), QStringLiteral("Extension 1"));
            QVERIFY(!watching[QStringLiteral("watched")].toBool());
            extensions.episodeWatched({QStringLiteral("Other"), 0, 1, 3}); // Not this one.
            QVERIFY(!row(extensions.watching(), 0)[QStringLiteral("watched")].toBool());
            extensions.episodeWatched({QStringLiteral("Show"), 0, 1, 3});
            QVERIFY(row(extensions.watching(), 0)[QStringLiteral("watched")].toBool());

            // From another plugin, opening it again chooses the next episode.
            extensions.openSource(QStringLiteral("2"));
            host.flush();
            extensions.openSaved(QStringLiteral("1"), QStringLiteral("/s"));
            QCOMPARE(extensions.sourceId(), QStringLiteral("1"));
            host.flush();
            QCOMPARE(extensions.item().toMap()[QStringLiteral("title")].toString(), QStringLiteral("Show"));
            QCOMPARE(extensions.episode(), 1); // Episode 2
            QCOMPARE(extensions.streams().size(), 1);

            // Not seen to the end: the same one again.
            extensions.play(0);
            extensions.closeItem();
            extensions.openSaved(QStringLiteral("1"), QStringLiteral("/s"));
            host.flush();
            QCOMPARE(extensions.episode(), 1);

            // After the newest one there is nothing yet.
            extensions.openEpisode(2);
            host.flush();
            extensions.play(0);
            extensions.episodeWatched({QStringLiteral("Show"), 0, 3, 3});
            extensions.openSaved(QStringLiteral("1"), QStringLiteral("/s"));
            host.flush();
            QCOMPARE(extensions.episode(), -1);
            QVERIFY(notices.last()[0].toString().contains(u"Episode 3"));
        }
        // Kept, also when the plugin is gone.
        host.have.remove(QStringLiteral("1"));
        ExtensionController again(host, settings);
        QSignalSpy notices(&again, &ExtensionController::notice);
        QCOMPARE(again.watching().size(), 1);
        QCOMPARE(again.favorites().size(), 1);
        QVERIFY(!row(again.favorites(), 0)[QStringLiteral("available")].toBool());
        QCOMPARE(row(again.favorites(), 0)[QStringLiteral("sourceName")].toString(), QStringLiteral("Extension 1"));
        again.openSaved(QStringLiteral("1"), QStringLiteral("/s"));
        QVERIFY(again.item().isNull());
        QCOMPARE(notices.size(), 1);
        again.removeFavorite(QStringLiteral("1"), QStringLiteral("/s"));
        again.forgetWatching(QStringLiteral("1"), QStringLiteral("/s"));
        QVERIFY(again.favorites().isEmpty());
        QVERIFY(again.watching().isEmpty());
    }

    void listsTheOldestEpisodeFirst_data()
    {
        QTest::addColumn<QString>("listed");
        QTest::addColumn<QString>("shown");
        const auto names = [](const QStringList &titles) { return titles.join(u'|'); };
        QTest::newRow("newest first") << names({"Special", "Episode 3", "Episode 2", "Episode 1"}) << names({"Episode 1", "Episode 2", "Episode 3", "Special"});
        QTest::newRow("oldest first") << names({"Episode 1", "Episode 2", "Special"}) << names({"Episode 1", "Episode 2", "Special"});
        QTest::newRow("seasons") << names({"S2 E1", "S1 E2", "S1 E1"}) << names({"S1 E1", "S1 E2", "S2 E1"});
        QTest::newRow("newest season first") << names({"S2 E1", "S2 E2", "S2 E3", "S1 E1", "S1 E2"}) << names({"S2 E1", "S2 E2", "S2 E3", "S1 E1", "S1 E2"});
        QTest::newRow("by date") << names({"The End@300", "Middle@200", "Beginning@100"}) << names({"Beginning", "Middle", "The End"});
        QTest::newRow("unclear") << names({"The End", "Beginning"}) << names({"The End", "Beginning"});
    }

    void listsTheOldestEpisodeFirst()
    {
        QFETCH(QString, listed);
        QFETCH(QString, shown);
        JsonSettingsStore settings{QString()};
        FakeExtensionHost host;
        host.have.insert(QStringLiteral("1"), FakeExtensionHost::extension(QStringLiteral("1")));
        host.answers[QStringLiteral("getPopular")] = json("{'list': [{'name': 'Show', 'link': '/s'}]}");
        QJsonArray episodes;
        for (const QString &entry : listed.split(u'|'))
            episodes.append(QJsonObject{{QStringLiteral("name"), entry.section(u'@', 0, 0)},
                                        {QStringLiteral("url"), entry},
                                        {QStringLiteral("dateUpload"), entry.section(u'@', 1)}});
        host.answers[QStringLiteral("getDetail")] = QJsonObject{{QStringLiteral("episodes"), episodes}};
        ExtensionController extensions(host, settings);
        extensions.openSource(QStringLiteral("1"));
        host.flush();
        extensions.openItem(0);
        host.flush();
        QStringList titles;
        for (const QVariant &episode : extensions.episodes())
            titles.append(episode.toMap()[QStringLiteral("title")].toString());
        QCOMPARE(titles.join(u'|'), shown);

        // The order shown is a choice that stays.
        QVERIFY(!extensions.isNewestFirst());
        extensions.setNewestFirst(true);
        QVERIFY(ExtensionController(host, settings).isNewestFirst());
    }

    void showsOneSeason()
    {
        JsonSettingsStore settings{QString()};
        FakeExtensionHost host;
        host.have.insert(QStringLiteral("1"), FakeExtensionHost::extension(QStringLiteral("1")));
        host.answers[QStringLiteral("getPopular")] = json("{'list': [{'name': 'Show', 'link': '/s'}, {'name': 'Other', 'link': '/o'}]}");
        // The newest season first, its episodes in order.
        host.answers[QStringLiteral("getDetail")] = json(
            "{'episodes': [{'name': 'S2 E1', 'url': '/s/21'}, {'name': 'S2 E2', 'url': '/s/22'}, {'name': 'S1 E1', 'url': '/s/11'},"
            "{'name': 'S1 E2', 'url': '/s/12'}, {'name': 'Special 1', 'url': '/s/x'}]}");
        host.answers[QStringLiteral("getVideoList")] = json("[{'url': 'https://cdn.example/s.m3u8', 'quality': '1080p'}]");
        ExtensionController extensions(host, settings);
        const auto shown = [&] {
            QStringList titles;
            for (const QVariant &episode : extensions.shownEpisodes())
                titles.append(episode.toMap()[QStringLiteral("title")].toString());
            return titles.join(u'|');
        };
        extensions.openSource(QStringLiteral("1"));
        host.flush();
        extensions.openItem(0);
        host.flush();
        QCOMPARE(extensions.seasons().size(), 3);
        QCOMPARE(row(extensions.seasons(), 0)[QStringLiteral("text")].toString(), QStringLiteral("Season 1"));
        QCOMPARE(row(extensions.seasons(), 2)[QStringLiteral("text")].toString(), QStringLiteral("Specials"));
        QCOMPARE(extensions.season(), 1);
        QCOMPARE(shown(), QStringLiteral("S1 E1|S1 E2"));
        extensions.setNewestFirst(true);
        QCOMPARE(shown(), QStringLiteral("S1 E2|S1 E1"));
        extensions.setSeason(0);
        QCOMPARE(shown(), QStringLiteral("Special 1"));
        extensions.setSeason(7); // There is none.
        QCOMPARE(extensions.season(), 0);
        extensions.setSeason(2);
        QCOMPARE(shown(), QStringLiteral("S2 E2|S2 E1"));

        // Opened again, it shows the season being watched.
        extensions.openEpisode(row(extensions.shownEpisodes(), 0)[QStringLiteral("row")].toInt());
        host.flush();
        extensions.play(0);
        QCOMPARE(row(extensions.watching(), 0)[QStringLiteral("episode")].toString(), QStringLiteral("S2 E2"));
        extensions.closeItem();
        QVERIFY(extensions.seasons().isEmpty());
        extensions.openItem(0);
        host.flush();
        QCOMPARE(extensions.season(), 2);
        QCOMPARE(extensions.episode(), -1);

        // One season needs no choice.
        host.answers[QStringLiteral("getDetail")] = json("{'episodes': [{'name': 'S3 E1', 'url': '/o/1'}, {'name': 'S3 E2', 'url': '/o/2'}]}");
        extensions.openItem(1);
        host.flush();
        QVERIFY(extensions.seasons().isEmpty());
        QCOMPARE(extensions.shownEpisodes().size(), 2);
    }

    void playsTheNeighbours()
    {
        JsonSettingsStore settings{QString()};
        FakeExtensionHost host;
        host.have.insert(QStringLiteral("1"), FakeExtensionHost::extension(QStringLiteral("1")));
        host.answers[QStringLiteral("getPopular")] = json("{'list': [{'name': 'Show', 'link': '/s'}, {'name': 'Other', 'link': '/o'}]}");
        // Newest first, with a gap, a special and one episode twice.
        host.answers[QStringLiteral("getDetail")] = json(
            "{'episodes': [{'name': 'Special 1', 'url': '/s/x'}, {'name': 'S2 E1', 'url': '/s/21'}, {'name': 'S1 E4', 'url': '/s/14'},"
            "{'name': 'S1 E2 Dub', 'url': '/s/12d'}, {'name': 'S1 E2', 'url': '/s/12'}, {'name': 'S1 E1', 'url': '/s/11'}]}");
        host.answers[QStringLiteral("getVideoList")] = json(
            "[{'url': 'https://a.example/1.mkv', 'quality': 'Addon 4k · Show.S01E01.2160p-GRP · 9 GB'},"
            "{'url': 'https://a.example/2.mkv', 'quality': 'Addon 1080p · Show.S01E01.1080p-GRP · 2 GB'}]");
        ExtensionController extensions(host, settings);
        QSignalSpy played(&extensions, &ExtensionController::playRequested);
        QSignalSpy notices(&extensions, &ExtensionController::notice);
        const auto last = [&] { return played.last()[0].value<StreamRequest>(); };
        QCOMPARE(extensions.neighbourTitle(1), QString());
        extensions.playNeighbour(1); // Nothing was played yet.
        extensions.openSource(QStringLiteral("1"));
        host.flush();
        extensions.openItem(0);
        host.flush();
        extensions.openEpisode(0);
        host.flush();
        extensions.play(1);
        QCOMPARE(extensions.neighbourTitle(-1), QString());
        QCOMPARE(extensions.neighbourTitle(1), QStringLiteral("Show - S1 E2"));

        // The same kind of stream, also while something else is open.
        extensions.closeItem();
        host.answers[QStringLiteral("getVideoList")] = json(
            "[{'url': 'magnet:?xt=1', 'quality': 'Torrent'},"
            "{'url': 'https://a.example/3.mkv', 'quality': 'Addon 4k · Show.S01E02.2160p-GRP · 8 GB'},"
            "{'url': 'https://a.example/4.mkv', 'quality': 'Addon 1080p · Show.S01E02.1080p-GRP · 3 GB'}]");
        extensions.playNeighbour(1);
        QCOMPARE(host.lastArguments, QJsonArray{QStringLiteral("/s/12")});
        host.flush();
        QCOMPARE(played.size(), 2);
        QCOMPARE(last().source, QUrl(QStringLiteral("https://a.example/4.mkv")));
        QCOMPARE(last().title, QStringLiteral("Show - S1 E2"));
        QCOMPARE(last().episode, (StreamedEpisode{QStringLiteral("Show"), 1, 2, 4}));
        QCOMPARE(row(extensions.watching(), 0)[QStringLiteral("episode")].toString(), QStringLiteral("S1 E2"));

        // Over the gap, into the next season, and no special after the end.
        extensions.playNeighbour(1);
        host.flush();
        QCOMPARE(last().title, QStringLiteral("Show - S1 E4"));
        extensions.playNeighbour(1);
        host.flush();
        QCOMPARE(last().title, QStringLiteral("Show - S2 E1"));
        QCOMPARE(extensions.neighbourTitle(1), QString());
        extensions.playNeighbour(-1);
        host.flush();
        QCOMPARE(last().title, QStringLiteral("Show - S1 E4"));
        extensions.playNeighbour(0);
        host.flush();
        QCOMPARE(last().title, QStringLiteral("Show - S1 E4"));
        QCOMPARE(played.size(), 6);

        // Something else was opened before the answer came.
        extensions.playNeighbour(1);
        extensions.setCurrent(last().source); // Still the same.
        extensions.setCurrent(QUrl(QStringLiteral("file:///C:/other.mkv")));
        host.flush();
        QCOMPARE(played.size(), 6);

        host.answers[QStringLiteral("getVideoList")] = json("[]");
        extensions.playNeighbour(1);
        host.flush();
        QCOMPARE(played.size(), 6);
        QVERIFY(notices.last()[0].toString().contains(u"S2 E1"));
    }

    void filmLeavesWhenSeen()
    {
        JsonSettingsStore settings{QString()};
        FakeExtensionHost host;
        host.have.insert(QStringLiteral("1"), FakeExtensionHost::extension(QStringLiteral("1")));
        host.answers[QStringLiteral("getPopular")] = json("{'list': [{'name': 'Film', 'link': '/f'}]}");
        host.answers[QStringLiteral("getDetail")] = json("{'chapters': [{'name': 'Watch', 'url': '/f/1'}]}");
        host.answers[QStringLiteral("getVideoList")] = json("[{'url': 'https://cdn.example/f.mp4', 'quality': '720p'}]");
        ExtensionController extensions(host, settings);
        extensions.openSource(QStringLiteral("1"));
        host.flush();
        extensions.openItem(0);
        host.flush();
        extensions.play(0);
        QCOMPARE(row(extensions.watching(), 0)[QStringLiteral("episode")].toString(), QString());
        extensions.episodeWatched({QStringLiteral("Film"), 0, 1, 1});
        QVERIFY(extensions.watching().isEmpty());
    }

    void pluginsCanBeSwitchedOff()
    {
        JsonSettingsStore settings{QString()};
        FakeExtensionHost host;
        host.have.insert(QStringLiteral("1"), FakeExtensionHost::extension(QStringLiteral("1")));
        host.answers[QStringLiteral("getPopular")] = json("{'list': [{'name': 'Show', 'link': '/s'}, {'name': 'Other', 'link': '/o'}]}");
        host.answers[QStringLiteral("getDetail")] = json("{'episodes': [{'name': 'Episode 1', 'url': '/s/1'}, {'name': 'Episode 2', 'url': '/s/2'}]}");
        host.answers[QStringLiteral("getVideoList")] = json("[{'url': 'https://cdn.example/s.m3u8', 'quality': '1080p'}]");
        {
            ExtensionController extensions(host, settings);
            QVERIFY(extensions.isContinueWatchingOn());
            QVERIFY(extensions.isFavoritesOn());
            extensions.openSource(QStringLiteral("1"));
            host.flush();
            extensions.openItem(0);
            host.flush();
            extensions.toggleFavorite();
            extensions.openEpisode(0);
            host.flush();
            extensions.play(0);
            QCOMPARE(extensions.watching().size(), 1);
            QCOMPARE(extensions.favorites().size(), 1);

            // Off: nothing shown or added, and the favorite button does nothing.
            QSignalSpy changes(&extensions, &ExtensionController::savedChanged);
            extensions.setContinueWatchingOn(false);
            extensions.setFavoritesOn(false);
            QCOMPARE(changes.size(), 2);
            QVERIFY(extensions.watching().isEmpty());
            QVERIFY(extensions.favorites().isEmpty());
            QVERIFY(!extensions.isFavorite());
            extensions.closeItem();
            extensions.openItem(1);
            host.flush();
            extensions.toggleFavorite();
            extensions.openEpisode(1);
            host.flush();
            QSignalSpy played(&extensions, &ExtensionController::playRequested);
            extensions.play(0);
            QCOMPARE(played.size(), 1); // It plays all the same.
            extensions.episodeWatched({QStringLiteral("Other"), 0, 2, 2});
        }
        // Remembered, and what was kept before is still there.
        ExtensionController again(host, settings);
        QVERIFY(!again.isContinueWatchingOn());
        QVERIFY(!again.isFavoritesOn());
        again.setContinueWatchingOn(true);
        again.setFavoritesOn(true);
        QCOMPARE(again.watching().size(), 1);
        QCOMPARE(again.favorites().size(), 1);
        QCOMPARE(row(again.watching(), 0)[QStringLiteral("title")].toString(), QStringLiteral("Show"));
        QVERIFY(!row(again.watching(), 0)[QStringLiteral("watched")].toBool());
    }

    void showsSettings()
    {
        JsonSettingsStore settings{QString()};
        FakeExtensionHost host;
        host.have.insert(QStringLiteral("1"), FakeExtensionHost::extension(QStringLiteral("1")));
        host.answers[QStringLiteral("getSourcePreferences")] = json(
            "[{'key': 'q', 'listPreference': {'title': 'Quality', 'valueIndex': 1, 'entries': ['Low', 'High'], 'entryValues': ['l', 'h']}},"
            "{'key': 's', 'switchPreferenceCompat': {'title': 'Switch', 'value': true}},"
            "{'key': 'm', 'multiSelectListPreference': {'title': 'Many', 'entries': ['A', 'B'], 'entryValues': ['a', 'b'], 'values': ['b']}},"
            "{'key': 't', 'editTextPreference': {'title': 'Text', 'value': 'x'}},"
            "{'key': '?', 'somethingNew': {'title': 'Unknown'}}]");
        ExtensionController extensions(host, settings);
        extensions.openSource(QStringLiteral("1"));
        extensions.loadOptions();
        host.flush();
        QCOMPARE(extensions.options().size(), 4);
        QCOMPARE(row(extensions.options(), 0)[QStringLiteral("value")].toString(), QStringLiteral("h"));
        QCOMPARE(row(extensions.options(), 1)[QStringLiteral("value")].toBool(), true);
        QCOMPARE(row(extensions.options(), 2)[QStringLiteral("value")].toList(), QVariantList{QStringLiteral("b")});
        extensions.setOption(QStringLiteral("q"), QStringLiteral("l"));
        QCOMPARE(host.chosen.value(u"q").toString(), QStringLiteral("l"));
        QCOMPARE(row(extensions.options(), 0)[QStringLiteral("value")].toString(), QStringLiteral("l"));
        extensions.loadOptions();
        host.flush();
        QCOMPARE(row(extensions.options(), 0)[QStringLiteral("value")].toString(), QStringLiteral("l"));
        // Also of an extension that is not open, from the plugin's page.
        extensions.openSource({});
        QVERIFY(extensions.options().isEmpty());
        extensions.loadOptions(QStringLiteral("1"));
        host.flush();
        QCOMPARE(extensions.options().size(), 4);
        extensions.setOption(QStringLiteral("q"), QStringLiteral("h"));
        QCOMPARE(host.chosen.value(u"q").toString(), QStringLiteral("h"));
    }
};

QTEST_GUILESS_MAIN(TestExtensionController)
#include "tst_extensioncontroller.moc"
