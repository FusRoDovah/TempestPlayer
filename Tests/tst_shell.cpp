#include "Controllers/AnimeController.h"
#include "Controllers/AnimeSyncController.h"
#include "Controllers/AudioController.h"
#include "Controllers/CastController.h"
#include "Controllers/RelatedController.h"
#include "Controllers/ChapterController.h"
#include "Controllers/PresenceController.h"
#include "Controllers/ExtensionController.h"
#include "Controllers/HistoryController.h"
#include "Controllers/LyricsController.h"
#include "Controllers/PictureController.h"
#include "Controllers/PlaybackController.h"
#include "Controllers/PlaylistController.h"
#include "Controllers/ArtistController.h"
#include "Controllers/StatsController.h"
#include "Controllers/StreamController.h"
#include "Controllers/StremioController.h"
#include "Controllers/TagController.h"
#include "Controllers/TrackController.h"
#include "Controllers/VideoController.h"
#include "Controllers/LookController.h"
#include "MotifImageProvider.h"
#include "Controllers/HomeShareController.h"
#include "Controllers/WatchSyncController.h"
#include "ControllersQml.h"
#include "JsonSettingsStore.h"
#include "Support/FakeExtensionHost.h"
#include "Support/FakePlaybackEngine.h"
#include "Support/TestLibraryServices.h"
#include "TagWriter.h"
#include "SharedThemeFolder.h"
#include "TempestWatchFolder.h"

#include <QDir>
#include <functional>
#include <QJsonDocument>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTest>

using namespace tempest;

// Loads the real interface with a fake engine. Any QML warning is a failure.
class TestShell : public QObject {
    Q_OBJECT
private slots:
    void init() { QTest::failOnWarning(); }

    void loadsAndReactsToPlayback()
    {
        FakePlaybackEngine engine;
        JsonSettingsStore settings{QString()};
        PlaybackController player(engine, settings);
        AudioController audio(engine, settings);
        TrackController tracks(engine, player);
        TestLibraryServices services;
        LibraryController library(services.services());
        TagWriter tagWriter;
        TagController tags({.runner = services.runner, .files = services.files, .writer = tagWriter, .artworkUrl = services.services().artworkUrl});
        connect(&tags, &TagController::finished, &library, &LibraryController::rescan);
        PlaylistController playlists(services.runner);
        HistoryController history(services.runner);
        StatsController stats(services.runner);
        ArtistController artist(services.runner);
        VideoController videos(services.runner);
        StreamController streams(engine, player);
        ChapterController chapters(engine, player);
        QTemporaryDir pictures;
        PictureController picture(engine, player, settings, pictures.path());
        FakeExtensionHost extensionHost;
        extensionHost.have.insert(QStringLiteral("1"), FakeExtensionHost::extension(QStringLiteral("1")));
        const QUrl repository(QStringLiteral("https://a.example/index.json"));
        extensionHost.indexes.insert(repository, {{FakeExtensionHost::extension(QStringLiteral("2"))}, 3});
        const auto answer = [&](const char *method, QByteArray json) {
            extensionHost.answers[QLatin1String(method)] = QJsonDocument::fromJson('[' + json.replace('\'', '"') + ']').array().at(0);
        };
        answer("supportsLatest", "true");
        answer("getPopular", "{'list': [{'name': 'Film', 'link': '/f'}]}");
        answer("getDetail", "{'description': 'About', 'episodes': [{'name': 'Film', 'url': '/f/1'}]}");
        answer("getVideoList", "[{'url': 'https://a.example/f.mp4', 'quality': '720p'}]");
        answer("getSourcePreferences", "[{'key': 'q', 'listPreference': {'title': 'Quality', 'entries': ['A'], 'entryValues': ['a']}},"
            "{'key': 's', 'switchPreferenceCompat': {'title': 'Switch', 'value': true}}, {'key': 't', 'editTextPreference': {'title': 'Text'}},"
            "{'key': 'm', 'multiSelectListPreference': {'title': 'Many', 'entries': ['A'], 'entryValues': ['a'], 'values': ['a']}}]");
        // A Stremio addon with a catalog, and one for streams only.
        FakeExtensionHost addonHost;
        const auto addon = [&](const QString &id, const char *manifest) {
            ExtensionInfo info = FakeExtensionHost::extension(kStremioPrefix + id);
            info.entry = QJsonDocument::fromJson(QByteArray(manifest).replace('\'', '"')).object();
            addonHost.have.insert(info.id, info);
        };
        addon(QStringLiteral("a"), "{'resources': ['catalog', 'meta'], 'types': ['movie'], 'catalogs': [{'type': 'movie', 'id': 'top'}],"
                                   "'behaviorHints': {'configurable': true}, 'description': 'Lists films.'}");
        addon(QStringLiteral("b"), "{'resources': [{'name': 'stream', 'types': ['movie'], 'idPrefixes': ['tt']}], 'types': ['movie']}");
        ExtensionController extensions(extensionHost, settings, &addonHost);
        class FakeCast final : public ICastFinder {
        public:
            void find(const Query &, Done done) override
            {
                done(Cast{QStringLiteral("Film"), 1927, QStringLiteral("AniList"), QStringLiteral("https://a.example/"),
                          {{QStringLiteral("Maria"), {}, true, true, {{QStringLiteral("A"), QStringLiteral("Japanese"), {}}, {QStringLiteral("B"), QStringLiteral("English"), {}}}}}});
            }
            void cancel() override {}
        } castFinder;
        CastController cast(castFinder, settings, extensions);
        class FakeRelated final : public IRelatedFinder {
        public:
            void find(const Query &, Done done) override
            {
                done(Related{QStringLiteral("Show"), 2018, {}, {{.id = 2, .title = QStringLiteral("Film"), .relation = QStringLiteral("SEQUEL"), .format = QStringLiteral("MOVIE")}}});
            }
            void cancel() override {}
        } relatedFinder;
        RelatedController related(relatedFinder, &extensions);
        RelatedController seriesRelated(relatedFinder);
        StremioController stremio(addonHost);
        connect(&stremio, &StremioController::addonsChanged, &extensions, &ExtensionController::addonsChanged);
        class NoPresence final : public IPresence {
        public:
            void setActivity(const std::optional<PresenceActivity> &) override {}
            bool isConnected() const override { return false; }
        } noPresence;
        SubtitleStyleController subtitleStyle(engine, settings, {QVariantMap{{QStringLiteral("text"), QStringLiteral("Default")}, {QStringLiteral("value"), QString()}}});
        PresenceController presence(player, noPresence, settings, [](bool) {});
        connect(&library, &LibraryController::libraryChanged, &videos, &VideoController::reload);
        connect(&playlists, &PlaylistController::enqueueRequested, &player, &PlaybackController::enqueue);
        connect(&library, &LibraryController::playRequested, &player, &PlaybackController::playTracks);

        class Finder final : public ILyricsFinder {
        public:
            void find(const Song &, Done done) override { done(QStringLiteral("[00:00]\u4e8b\u4ef6\n[00:01]\uc0ac\ub791\n[00:02]")); }
            void cancel() override {}
        } lyricsFinder;
        LyricsController lyrics(player, settings, {}, lyricsFinder);
        lyrics.setOnline(true);

        class AnimeFinder final : public IAnimeFinder {
        public:
            void find(const Query &, Done done) override
            {
                AnimeEntry entry;
                entry.id = 1;
                entry.title = QStringLiteral("Show");
                entry.names = {entry.title};
                entry.description = QStringLiteral("About it. ").repeated(200);
                entry.format = AnimeEntry::Format::Series;
                entry.genres = {QStringLiteral("Action")};
                done(QList{entry});
            }
            void cancel() override {}
            void loadCover(const AnimeEntry &, CoverDone done) override { done({}); }
        } animeFinder;
        AnimeController anime(videos, settings, animeFinder);
        class Account final : public IAnimeAccount {
        public:
            bool needsClientId() const override { return true; }
            QString clientId() const override { return {}; }
            void setClientId(const QString &) override {}
            bool isSignedIn() const override { return signedIn; }
            bool isSigningIn() const override { return false; }
            void signIn() override { signedIn = true; emit sessionChanged(); }
            void cancelSignIn() override {}
            void signOut() override {}
            void loadList(ListDone done) override { done(List{QStringLiteral("Somebody"), {{1, {Status::Planned, 0}}}}); }
            void save(int, const Change &change, SaveDone done) override { done(Entry{change.status.value_or(Status::Watching), change.progress.value_or(0)}); }
            bool signedIn = false;
        } account;
        AnimeSyncController animeSync(anime, videos, settings, account);
        QTemporaryDir watchHome;
        QVERIFY(QFile(QDir(watchHome.path()).filePath(QStringLiteral("library.db"))).open(QIODevice::WriteOnly));
        TempestWatchFolder watchFolder(watchHome.path());
        WatchSyncController watchSync(videos, settings, watchFolder);
        QTemporaryDir themeHome;
        HomeShareController homeShare(services.runner, settings, themeHome.path());
        SharedThemeFolder themeFolder(QStringLiteral("tempestplayer"), themeHome.path(), QStringLiteral(TEMPEST_THEMES_DIR));
        LookController look(themeFolder, settings);
        LookControllerQml::instance = &look;

        QQmlEngine qml;
        auto *motifImages = new MotifImageProvider; // as in the app: the theme's background art
        motifImages->setParts(look.motifKey(), look.motif());
        QObject::connect(&look, &LookController::motifReplaced, &qml, [&look, motifImages] { motifImages->setParts(look.motifKey(), look.motif()); });
        qml.addImageProvider(QStringLiteral("motif"), motifImages);
        QQmlComponent component(&qml, "Tempest.Ui", "Shell");
        QQuickWindow window;
        window.resize(1280, 800);
        std::unique_ptr<QObject> object(component.createWithInitialProperties(
            {{QStringLiteral("player"), QVariant::fromValue(&player)},
             {QStringLiteral("library"), QVariant::fromValue(&library)},
             {QStringLiteral("playlists"), QVariant::fromValue(&playlists)},
             {QStringLiteral("history"), QVariant::fromValue(&history)},
             {QStringLiteral("stats"), QVariant::fromValue(&stats)},
             {QStringLiteral("artist"), QVariant::fromValue(&artist)},
             {QStringLiteral("audio"), QVariant::fromValue(&audio)},
             {QStringLiteral("tracks"), QVariant::fromValue(&tracks)},
             {QStringLiteral("subtitleStyle"), QVariant::fromValue(&subtitleStyle)},
             {QStringLiteral("videos"), QVariant::fromValue(&videos)},
             {QStringLiteral("anime"), QVariant::fromValue(&anime)},
             {QStringLiteral("animeSync"), QVariant::fromValue(&animeSync)},
             {QStringLiteral("watchSync"), QVariant::fromValue(&watchSync)},
             {QStringLiteral("homeShare"), QVariant::fromValue(&homeShare)},
             {QStringLiteral("streams"), QVariant::fromValue(&streams)},
             {QStringLiteral("chapters"), QVariant::fromValue(&chapters)},
             {QStringLiteral("picture"), QVariant::fromValue(&picture)},
             {QStringLiteral("lyrics"), QVariant::fromValue(&lyrics)},
             {QStringLiteral("extensions"), QVariant::fromValue(&extensions)},
             {QStringLiteral("cast"), QVariant::fromValue(&cast)},
             {QStringLiteral("related"), QVariant::fromValue(&related)},
             {QStringLiteral("seriesRelated"), QVariant::fromValue(&seriesRelated)},
             {QStringLiteral("stremio"), QVariant::fromValue(&stremio)},
             {QStringLiteral("presence"), QVariant::fromValue(&presence)},
             {QStringLiteral("tags"), QVariant::fromValue(&tags)}}));
        QVERIFY2(object, qPrintable(component.errorString()));
        auto *shell = qobject_cast<QQuickItem *>(object.get());
        QVERIFY(shell);
        shell->setParentItem(window.contentItem());
        shell->setSize(window.size());
        window.show();
        shell->forceActiveFocus();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QCOMPARE(shell->property("page").toString(), QStringLiteral("home"));

        // Something for the statistics to show.
        services.runner.write([](IStore &store) {
            for (const MediaKind kind : {MediaKind::Music, MediaKind::Video}) {
                HistoryItem item;
                item.id = QString::number(int(kind));
                item.title = QStringLiteral("Played");
                item.kind = kind;
                item.startedAtMs = QDateTime::currentMSecsSinceEpoch();
                item.playedMs = 90 * 60'000;
                store.user().saveHistory(item);
            }
        });
        const auto nowPlaying = [](QQuickItem *item) {
            while (item && !item->property("showsLyrics").isValid())
                item = item->parentItem();
            return item;
        };
        // Every page and view, first without and then with music.
        const auto visitAll = [&] {
            for (const auto *page : {"settings", "queue", "history", "stats", "playlists", "nowplaying", "videos", "anime", "url", "plugins", "extensions", "stremio", "catalog", "home", "music"}) {
                shell->setProperty("page", QLatin1String(page));
                QTest::qWait(50);
            }
            for (const auto view : {LibraryController::Artists, LibraryController::Genres, LibraryController::Tracks,
                                    LibraryController::Albums}) {
                library.setView(view);
                QTest::qWait(100);
            }
        };
        QTRY_VERIFY(library.isReady());
        visitAll();
        QTRY_COMPARE(stats.musicMs(), 90.0 * 60'000);
        // Copies, because this test also edits tags.
        const QDir samples(QStringLiteral(TEMPEST_FIXTURES "/Music"));
        const QDir music(services.dir.filePath(QStringLiteral("Music")));
        QVERIFY(music.mkpath(QStringLiteral(".")));
        for (const QString &name : samples.entryList(QDir::Files))
            QVERIFY(QFile::copy(samples.filePath(name), music.filePath(name)));
        library.addFolder(QUrl::fromLocalFile(music.path()));
        QTRY_VERIFY(library.trackTotal() > 0);
        visitAll();
        QTRY_VERIFY(!library.selection().isEmpty());
        library.play(0);
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);
        QCOMPARE(player.artist(), QStringLiteral("Rimuru"));
        playlists.create(QStringLiteral("Mix"), library.trackIds());
        QTRY_COMPARE(playlists.playlists()->rowCount(), 1);
        playlists.open(playlists.playlists()->index(0, 0).data(Qt::UserRole).toString());
        QTRY_VERIFY(playlists.tracks()->rowCount() > 0);
        playlists.enqueue(library.trackIds(), true);
        QTRY_COMPARE(player.queue()->count(), int(2 * library.trackIds().size()));
        history.reload();
        visitAll();

        // The look of subtitles.
        auto *subtitleDialog = shell->findChild<QObject *>(QStringLiteral("subtitleStyleDialog"));
        QVERIFY(subtitleDialog);
        QMetaObject::invokeMethod(subtitleDialog, "open");
        QTRY_VERIFY(subtitleDialog->property("opened").toBool());
        subtitleStyle.setProperty("backgroundOpacity", 0.5);
        QCOMPARE(engine.subtitleStyle().backgroundOpacity, 0.5);
        QTest::qWait(50);
        QTest::keyClick(&window, Qt::Key_Escape);
        QTRY_VERIFY(!subtitleDialog->property("visible").toBool());

        // Films and series, and Escape leads back from a series.
        services.runner.write(&videos, [&](IStore &store) {
            for (const auto *name : {"Show S01E01.mkv", "Show S02E01.mkv", "Metropolis (1927).mkv", "Clip.mkv"}) {
                const QString path = services.dir.filePath(QLatin1String(name));
                store.library().saveVideo({path, 1, 1}, name, QLatin1String(name), {.durationMs = 1000, .width = 0, .height = 0, .codec = {}, .picture = {}}, {}, {});
                if (path.endsWith(QStringLiteral("S01E01.mkv")))
                    store.user().saveVideoPosition(path, 500, false);
            }
            return true;
        }, [&](bool) { videos.reload(); });
        QTRY_COMPARE(videos.seriesTotal(), 1);
        visitAll();
        shell->setProperty("page", QStringLiteral("videos"));
        for (const auto view : {VideoController::Films, VideoController::Others, VideoController::Folders, VideoController::Series}) {
            videos.setView(view);
            QTest::qWait(50);
        }
        // The first card.
        QTest::mouseClick(&window, Qt::LeftButton, {}, {340, 200});
        QVERIFY(videos.opened()->isOpen());
        QTest::qWait(100);
        QTest::keyClick(&window, Qt::Key_Escape);
        QVERIFY(!videos.opened()->isOpen());
        QCOMPARE(shell->property("page").toString(), QStringLiteral("videos"));

        // The same series as an anime, and the dialog to correct it.
        shell->setProperty("page", QStringLiteral("anime"));
        QTest::qWait(50);
        anime.setOnline(true);
        QTRY_COMPARE(anime.list()->rowCount(), 1);
        QTest::qWait(50);
        QTest::mouseClick(&window, Qt::LeftButton, {}, {340, 200});
        QVERIFY(videos.opened()->isOpen());
        QVERIFY(!anime.details().isEmpty());
        QCOMPARE(seriesRelated.state(), RelatedController::Found);
        QTRY_VERIFY(std::ranges::any_of(shell->findChildren<QQuickItem *>(QStringLiteral("relatedStrip")), [](QQuickItem *strip) {
            return strip->isVisible() && strip->property("count").toInt() == 1;
        }));
        QVERIFY(!animeSync.canTrack());
        animeSync.signIn();
        QTRY_COMPARE(animeSync.status(), AnimeSyncController::Planned);
        QTest::qWait(50);
        animeSync.setStatus(AnimeSyncController::Paused);
        QCOMPARE(animeSync.status(), AnimeSyncController::Paused);
        anime.setTitles(AnimeController::EnglishTitles);
        QTest::qWait(50);
        auto *animeDialog = [&] {
            for (QObject *dialog : shell->findChildren<QObject *>(QStringLiteral("animeDialog"))) {
                if (dialog->parent()->property("visible").toBool())
                    return dialog;
            }
            return static_cast<QObject *>(nullptr);
        }();
        QVERIFY(animeDialog);
        QMetaObject::invokeMethod(animeDialog, "ask");
        QTRY_COMPARE(anime.results().size(), 1);
        QTest::qWait(50);
        anime.choose(1);
        QTest::qWait(50);
        QTest::keyClick(&window, Qt::Key_Escape);
        QTRY_VERIFY(!animeDialog->property("visible").toBool());
        QVERIFY(videos.opened()->isOpen());
        shell->setProperty("page", QStringLiteral("videos"));
        QVERIFY(!videos.opened()->isOpen());

        // An extension's list, one of its titles, and its settings.
        QVERIFY(extensions.addRepository(repository.toString()));
        shell->setProperty("page", QStringLiteral("extensions"));
        extensionHost.flush();
        QTest::qWait(50);
        auto *repositoryList = shell->findChild<QQuickItem *>(QStringLiteral("repositoryList"));
        QVERIFY(repositoryList);
        QTRY_COMPARE(repositoryList->property("count").toInt(), 1);
        // A repository's extensions open in a dialog, which filters by itself.
        auto *repositoryDialog = shell->findChild<QObject *>(QStringLiteral("repositoryDialog"));
        QVERIFY(repositoryDialog);
        QMetaObject::invokeMethod(repositoryDialog, "ask", Q_ARG(QString, repository.toString()));
        QTRY_VERIFY(repositoryDialog->property("opened").toBool());
        QCOMPARE(extensions.repositoryFilter(), repository.toString());
        auto *offered = shell->findChild<QQuickItem *>(QStringLiteral("offeredList"));
        QVERIFY(offered);
        QTRY_VERIFY(offered->property("count").toInt() > 0);
        // Typing goes on while the list below changes.
        auto *filter = shell->findChild<QQuickItem *>(QStringLiteral("pluginFilter"));
        QVERIFY(filter);
        filter->forceActiveFocus();
        for (const Qt::Key key : {Qt::Key_2, Qt::Key_X, Qt::Key_Backspace, Qt::Key_Backspace, Qt::Key_1}) {
            QTest::keyClick(&window, key);
            QTest::qWait(20);
        }
        QCOMPARE(filter->property("text").toString(), QStringLiteral("1"));
        QMetaObject::invokeMethod(repositoryDialog, "close");
        QTRY_VERIFY(!repositoryDialog->property("visible").toBool());
        QCOMPARE(extensions.repositoryFilter(), QString());
        QCOMPARE(extensions.searchText(), QString());
        // The installed ones have their settings on this page too.
        auto *pluginOptions = shell->findChild<QObject *>(QStringLiteral("pluginOptions"));
        QVERIFY(pluginOptions);
        pluginOptions->setProperty("extensionId", QStringLiteral("1"));
        QMetaObject::invokeMethod(pluginOptions, "open");
        QTest::qWait(50);
        QMetaObject::invokeMethod(pluginOptions, "close");
        QTest::qWait(50);
        auto *pluginEditor = shell->findChild<QObject *>(QStringLiteral("extensionEditor"));
        QVERIFY(pluginEditor);
        QMetaObject::invokeMethod(pluginEditor, "edit", Q_ARG(QString, QString()));
        QTest::qWait(50);
        QVERIFY(pluginEditor->property("visible").toBool());
        auto *script = shell->findChild<QQuickItem *>(QStringLiteral("extensionScript"));
        // Another example replaces an untouched one without asking.
        auto *exampleBox = shell->findChild<QQuickItem *>(QStringLiteral("exampleBox"));
        QVERIFY(exampleBox && exampleBox->isVisible());
        QMetaObject::invokeMethod(pluginEditor, "startFrom", Q_ARG(int, 1));
        QVERIFY(script->property("text").toString().contains(u"getSourcePreferences"));
        QCOMPARE(exampleBox->property("currentIndex").toInt(), 1);
        QVERIFY(!pluginEditor->property("changed").toBool());
        QMetaObject::invokeMethod(pluginEditor, "save"); // Without a name.
        script->forceActiveFocus();
        const int length = script->property("length").toInt();
        QTest::keyClick(&window, Qt::Key_Space); // Not for the player.
        QTest::keyClick(&window, Qt::Key_Return);
        QCOMPARE(script->property("length").toInt(), length + 3); // Below the space.
        QVERIFY(pluginEditor->property("changed").toBool());
        QMetaObject::invokeMethod(pluginEditor, "edit", Q_ARG(QString, QString()));
        QMetaObject::invokeMethod(pluginEditor, "close");
        QVERIFY(!pluginEditor->property("visible").toBool());
        QTest::qWait(50);
        // The app's own plugins are switched on and off on their page.
        shell->setProperty("page", QStringLiteral("plugins"));
        QTest::qWait(50);
        // Made by a Repeater, so only found through the items.
        const std::function<QQuickItem *(QQuickItem *, const QString &)> itemNamed = [&](QQuickItem *in, const QString &name) -> QQuickItem * {
            for (QQuickItem *child : in->childItems()) {
                if (child->objectName() == name)
                    return child;
                if (QQuickItem *found = itemNamed(child, name))
                    return found;
            }
            return nullptr;
        };
        // Looked up for each click: switching rebuilds the cards.
        const auto clickSwitch = [&] {
            QQuickItem *favoritesSwitch = itemNamed(window.contentItem(), QStringLiteral("pluginSwitch_favorites"));
            QVERIFY(favoritesSwitch && favoritesSwitch->isVisible());
            QTest::mouseClick(&window, Qt::LeftButton, {}, favoritesSwitch->mapToScene({favoritesSwitch->width() / 2, favoritesSwitch->height() / 2}).toPoint());
        };
        clickSwitch();
        QTRY_VERIFY(!extensions.isFavoritesOn());
        clickSwitch();
        QTRY_VERIFY(extensions.isFavoritesOn());
        // Stremio has a page of its own, and its addons with catalogs are sources.
        QVERIFY(itemNamed(window.contentItem(), QStringLiteral("plugin_stremio")));
        shell->setProperty("page", QStringLiteral("stremio"));
        QTest::qWait(50);
        auto *addonList = shell->findChild<QQuickItem *>(QStringLiteral("addonList"));
        QVERIFY(addonList);
        QTRY_COMPARE(addonList->property("count").toInt(), 2);
        QCOMPARE(extensions.sources().size(), 2);
        stremio.remove(kStremioPrefix + QStringLiteral("b"));
        QTRY_COMPARE(addonList->property("count").toInt(), 1);
        extensions.setStremioOn(false);
        QCOMPARE(extensions.sources().size(), 1);
        extensions.setStremioOn(true);
        QTest::qWait(50);
        shell->setProperty("page", QStringLiteral("catalog"));
        extensionHost.flush();
        QCOMPARE(extensions.sourceId(), QStringLiteral("1"));
        QCOMPARE(extensions.results()->rowCount(), 1);
        QTest::qWait(50);
        extensions.loadOptions();
        extensionHost.flush();
        auto *options = shell->findChild<QObject *>(QStringLiteral("extensionOptions"));
        QVERIFY(options);
        QMetaObject::invokeMethod(options, "open");
        QTest::qWait(50);
        QMetaObject::invokeMethod(options, "close");
        extensions.openItem(0);
        extensionHost.flush();
        QCOMPARE(extensions.streams().size(), 1);
        QTest::qWait(50);
        // The cast is only looked up when it is wanted.
        QCOMPARE(cast.state(), CastController::NotAsked);
        auto *castTab = shell->findChild<QQuickItem *>(QStringLiteral("besideEpisodes"));
        QVERIFY(castTab);
        QMetaObject::invokeMethod(castTab, "selected", Q_ARG(QVariant, QStringLiteral("cast")));
        QCOMPARE(cast.state(), CastController::Found);
        auto *castPeople = shell->findChild<QQuickItem *>(QStringLiteral("castPeople"));
        QVERIFY(castPeople);
        QTRY_VERIFY(castPeople->isVisible());
        QCOMPARE(castPeople->property("count").toInt(), 1);
        QTest::qWait(50);
        // Likewise what belongs to it.
        QCOMPARE(related.state(), RelatedController::NotAsked);
        QMetaObject::invokeMethod(castTab, "selected", Q_ARG(QVariant, QStringLiteral("related")));
        QCOMPARE(related.state(), RelatedController::Found);
        auto *relatedTitles = shell->findChild<QQuickItem *>(QStringLiteral("relatedTitles"));
        QVERIFY(relatedTitles);
        QTRY_VERIFY(relatedTitles->isVisible() && !castPeople->isVisible());
        QCOMPARE(relatedTitles->property("count").toInt(), 1);
        QTest::qWait(50);
        // Its status at AniList, also for what is not in the library.
        for (QObject *dialog : shell->findChildren<QObject *>(QStringLiteral("animeListDialog"))) {
            QMetaObject::invokeMethod(dialog, "ask", Q_ARG(QString, QStringLiteral("Show (Dub)")));
            QTRY_COMPARE(anime.results().size(), 1);
            QTest::qWait(50);
            animeSync.setStatusOf(1, AnimeSyncController::Dropped, 0);
            QTest::qWait(50);
            QMetaObject::invokeMethod(dialog, "close");
            QTRY_VERIFY(!dialog->property("visible").toBool());
        }
        QCOMPARE(animeSync.statusOf(1), AnimeSyncController::Dropped);
        QTest::keyClick(&window, Qt::Key_Escape);
        QVERIFY(extensions.item().isNull());

        // An artist opens from anywhere, and Escape leads back.
        shell->setProperty("page", QStringLiteral("playlists"));
        artist.open(QStringLiteral("rimuru"));
        QTRY_COMPARE(shell->property("page").toString(), QStringLiteral("artist"));
        QCOMPARE(artist.name(), QStringLiteral("Rimuru"));
        QVERIFY(artist.tracks()->rowCount() > 0);
        QTest::qWait(100);
        QTest::keyClick(&window, Qt::Key_Escape);
        QCOMPARE(shell->property("page").toString(), QStringLiteral("playlists"));

        // Every visible name is a link, in the mini player and in lists.
        for (const auto *page : {"home", "queue", "history", "playlists"}) {
            shell->setProperty("page", QLatin1String(page));
            QTest::qWait(100);
            const auto shown = [&] {
                QList<QQuickItem *> names;
                for (QQuickItem *text : shell->findChildren<QQuickItem *>(QStringLiteral("artistText"))) {
                    const QPointF middle = text->mapToScene({0, text->height() / 2});
                    if (text->isVisible() && text->width() > 20 && !text->property("artists").toStringList().isEmpty()
                        && QRectF(QPointF(), window.size()).contains(middle))
                        names.append(text);
                }
                return names;
            };
            QVERIFY(!shown().isEmpty());
            QQuickItem *text = shown().constLast();
            const int before = int(text->property("plain").toString().indexOf(text->property("artists").toStringList().constFirst()));
            const QPoint at = text->mapToScene({5 + before * 7.0, text->height() / 2}).toPoint();
            QTest::mouseMove(&window, at - QPoint(0, 1));
            QTest::qWait(50);
            QTest::mouseClick(&window, Qt::LeftButton, {}, at);
            QTRY_COMPARE(shell->property("page").toString(), QStringLiteral("artist"));
            QTest::keyClick(&window, Qt::Key_Escape);
            QCOMPARE(shell->property("page").toString(), QLatin1String(page));
        }
        playlists.close();

        // The lyrics of the song, and a click on a line plays from there.
        shell->setProperty("page", QStringLiteral("nowplaying"));
        auto *lyricsView = shell->findChild<QQuickItem *>(QStringLiteral("lyricsView"));
        QVERIFY(lyricsView);
        QCOMPARE(lyrics.state(), LyricsController::Idle);
        nowPlaying(lyricsView)->setProperty("showsLyrics", true);
        QTRY_COMPARE(lyrics.state(), LyricsController::Ready);
        QVERIFY(lyrics.hasReadings());
        QTest::qWait(50);
        QTest::mouseClick(&window, Qt::LeftButton, {}, lyricsView->mapToScene({60, 60}).toPoint());
        QCOMPARE(engine.positionMs(), 1000);
        QCOMPARE(lyrics.current(), 1);
        shell->setProperty("page", QStringLiteral("home"));

        player.open(QUrl::fromLocalFile(QCoreApplication::applicationFilePath()));
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);
        QCOMPARE(shell->property("page").toString(), QStringLiteral("home"));
        QTest::keyClick(&window, Qt::Key_Space);
        QCOMPARE(engine.state(), PlaybackState::Paused);

        QMetaObject::invokeMethod(shell, "expandPlayer");
        QCOMPARE(shell->property("page").toString(), QStringLiteral("nowplaying"));
        QTest::keyClick(&window, Qt::Key_Escape);
        QCOMPARE(shell->property("page").toString(), QStringLiteral("home"));

        // Shortcuts work on every page and leave text fields alone.
        QTest::keyClick(&window, Qt::Key_Up, Qt::ControlModifier);
        QCOMPARE(player.speed(), 1.25);
        QTest::keyClick(&window, Qt::Key_0, Qt::ControlModifier);
        QCOMPARE(player.speed(), 1.0);
        QTest::keyClick(&window, Qt::Key_F, Qt::ControlModifier);
        QCOMPARE(shell->property("page").toString(), QStringLiteral("music"));
        QCOMPARE(window.activeFocusItem()->objectName(), QStringLiteral("musicSearch"));
        QTest::keyClick(&window, Qt::Key_S);
        QCOMPARE(window.activeFocusItem()->property("text").toString(), QStringLiteral("s"));
        QVERIFY(!player.shuffle());
        QTest::keyClick(&window, Qt::Key_6, Qt::ControlModifier);
        QCOMPARE(shell->property("page").toString(), QStringLiteral("settings"));
        QTest::keyClick(&window, Qt::Key_S);
        QVERIFY(player.shuffle());
        // TempestWatch is there, so its part of the settings is.
        auto *watchCard = shell->findChild<QQuickItem *>(QStringLiteral("watchSyncCard"));
        QVERIFY(watchCard && watchCard->isVisible());
        watchSync.setEnabled(true);
        QTest::qWait(50);
        watchSync.setEnabled(false);
        audio.setGain(3, 4);
        engine.setAudioDevices({{QStringLiteral("a"), QStringLiteral("Speakers")}});
        QTest::keyClick(&window, Qt::Key_F1);
        QTest::qWait(50);
        QTest::keyClick(&window, Qt::Key_Escape);
        QTest::qWait(50);

        engine.setHasVideo(true);
        QCOMPARE(shell->property("page").toString(), QStringLiteral("video"));
        QTest::keyClick(&window, Qt::Key_Right);
        QCOMPARE(engine.positionMs(), 5000);
        engine.setTracks({{.kind = TrackKind::Audio, .id = 1, .language = QStringLiteral("ja"), .selected = true},
                          {.kind = TrackKind::Subtitle, .id = 1, .language = QStringLiteral("en")}});
        QTest::keyClick(&window, Qt::Key_C);
        QCOMPARE(tracks.subtitleTrack(), 1);
        QTest::keyClick(&window, Qt::Key_H);
        QCOMPARE(tracks.subtitleDelay(), 50);
        QTest::keyClick(&window, Qt::Key_X);
        QVERIFY(picture.isChanged());
        QTest::keyClick(&window, Qt::Key_P);
        QTest::keyClick(&window, Qt::Key_Period);
        QCOMPARE(engine.steps(), 1);
        auto *menu = shell->findChild<QObject *>(QStringLiteral("pictureMenu"));
        QVERIFY(menu);
        QMetaObject::invokeMethod(menu, "open");
        QTest::qWait(300); // Let animations and bindings settle.
        QVERIFY(menu->property("visible").toBool());
        QTest::keyClick(&window, Qt::Key_Escape);
        QTRY_VERIFY(!menu->property("visible").toBool());

        // The editor opens for one track and for several.
        auto *editor = shell->findChild<QObject *>(QStringLiteral("tagEditor"));
        QVERIFY(editor);
        library.setView(LibraryController::Tracks);
        QTRY_VERIFY(library.trackIds().size() > 1);
        for (const int row : {0, -1}) {
            tags.edit(library.trackIds(row));
            QTRY_VERIFY(editor->property("opened").toBool());
            QTest::qWait(100);
            if (row == 0)
                QTest::keyClick(&window, Qt::Key_End);
            QTest::keyClick(&window, Qt::Key_Z);
            QTest::keyClick(&window, Qt::Key_Return);
            QTRY_VERIFY(!editor->property("visible").toBool());
            QTRY_VERIFY(!tags.isSaving());
            QTRY_VERIFY(!library.isScanning());
        }
        QTRY_COMPARE(library.tracks()->index(0, 0).data(library.tracks()->roleNames().key("artist")).toString(), QStringLiteral("z"));
    }
};

QTEST_MAIN(TestShell)
#include "tst_shell.moc"
