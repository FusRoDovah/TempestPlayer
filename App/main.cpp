#include "AniList.h"
#include "AniListAccount.h"
#include "AniListClient.h"
#include "Controllers/AnimeController.h"
#include "Controllers/AnimeSyncController.h"
#include "Controllers/CastController.h"
#include "Controllers/RelatedController.h"
#include "Controllers/AudioController.h"
#include "Controllers/ChapterController.h"
#include "Controllers/ExtensionController.h"
#include "Controllers/HistoryController.h"
#include "Controllers/LibraryController.h"
#include "Controllers/TagController.h"
#include "Controllers/LyricsController.h"
#include "Controllers/PictureController.h"
#include "Controllers/PlaybackController.h"
#include "Controllers/PresenceController.h"
#include "Controllers/PlaylistController.h"
#include "Controllers/ArtistController.h"
#include "Controllers/StatsController.h"
#include "Controllers/StreamController.h"
#include "Controllers/StremioController.h"
#include "Controllers/SubtitleStyleController.h"
#include "Controllers/TrackController.h"
#include "Controllers/VideoController.h"
#include "Controllers/LookController.h"
#include "MotifImageProvider.h"
#include "Controllers/HomeShareController.h"
#include "Controllers/WatchSyncController.h"
#include "ControllersQml.h"
#include "CoverArtArchive.h"
#include "CredentialManagerStore.h"
#include "DeezerCovers.h"
#include "DiscordIpc.h"
#include "SharedThemeFolder.h"
#include "TempestWatchFolder.h"
#include "FileLogger.h"
#include "JsonSettingsStore.h"
#include "LrclibLyrics.h"
#include "MangayomiExtensions.h"
#include "StremioAddons.h"
#include "MediaFiles.h"
#include "TagWriter.h"
#include "MpvPlaybackEngine.h"
#include "MpvVideoItem.h"
#include "OnlineCast.h"
#include "OnlineRelated.h"
#include "Services/DisplayKeeper.h"
#include "Services/HistoryRecorder.h"
#include "Services/MediaControlsLink.h"
#include "Services/PlaybackSwitch.h"
#include "Services/QueueKeeper.h"
#include "Services/EpisodePresence.h"
#include "Services/StoreRunner.h"
#include "Services/StreamedEpisodeKeeper.h"
#include "Services/VideoProgressKeeper.h"
#include "SqliteStore.h"
#include "TagReader.h"
#include "VideoProbe.h"
#include "WindowsFolderWatcher.h"
#include "WindowsMediaControls.h"
#include "YouTubeEngine.h"
#ifdef TEMPEST_WITH_SPOTIFY
#include "SpotifyApi.h"
#include "SpotifyAuth.h"
#include "SpotifyController.h"
#include "SpotifyEngine.h"

#include <QNetworkAccessManager>
#endif

#include <QCommandLineParser>
#include <QDesktopServices>
#include <QDir>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QtWebView>
#include <QtPlugin>

#include <windows.h>
#include <shobjidl_core.h>

// AVIF pictures, which some websites send as covers (Infrastructure/Images).
Q_IMPORT_PLUGIN(AvifImagePlugin)

using namespace tempest;

int main(int argc, char *argv[])
{
    // libmpv draws with Direct3D 11, so Qt has to use it as well.
    QQuickWindow::setGraphicsApi(QSGRendererInterface::Direct3D11);

    // Identifies the application in the taskbar and the media controls.
    SetCurrentProcessExplicitAppUserModelID(L"TempestPlayer.TempestPlayer");

    QtWebView::initialize();
    QGuiApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("TempestPlayer"));
    QCoreApplication::setApplicationVersion(QStringLiteral(TEMPEST_VERSION));

    QCommandLineParser arguments;
    arguments.addHelpOption();
    arguments.addVersionOption();
    arguments.addPositionalArgument(QStringLiteral("file"), QStringLiteral("File to play"));
    const QCommandLineOption dataFolder(QStringLiteral("data-folder"),
                                        QStringLiteral("Keep settings, library and logs in this folder."),
                                        QStringLiteral("folder"));
    arguments.addOption(dataFolder);
    arguments.process(app);
    const auto dataLocation = [&](QStandardPaths::StandardLocation standard) {
        return QDir(arguments.isSet(dataFolder) ? arguments.value(dataFolder)
                                                : QStandardPaths::writableLocation(standard));
    };

    const QDir localData = dataLocation(QStandardPaths::AppLocalDataLocation);
    if (!FileLogger::install({.directory = localData.filePath(QStringLiteral("logs"))}))
        qWarning("Could not open the log file; continuing without it");
    qInfo("TempestPlayer %s started", TEMPEST_VERSION);

    const QDir roamingData = dataLocation(QStandardPaths::AppDataLocation);
    JsonSettingsStore settings(roamingData.filePath(QStringLiteral("settings.json")));
    if (settings.load() == JsonSettingsStore::LoadStatus::Recovered)
        qWarning("The settings file was damaged; a copy was kept and defaults are used");

    const MpvHandle mpv = createMpv();
    if (!mpv)
        return 1;
    // For YouTube's player. The view would otherwise keep its data next to the
    // program, wait for a click before playing, and handle media keys as well.
    qputenv("WEBVIEW2_USER_DATA_FOLDER", QDir::toNativeSeparators(localData.filePath(QStringLiteral("webview"))).toUtf8());
    qputenv("WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS",
            "--autoplay-policy=no-user-gesture-required --disable-features=HardwareMediaKeyHandling,MediaSessionService");
    MpvPlaybackEngine mpvEngine(mpv);
    YouTubeEngine youtube;
    PlaybackSwitch web(mpvEngine, youtube, &StreamController::isYouTube);
    // Sign-ins stay in Windows Credential Manager.
    CredentialManagerStore secrets;
#ifdef TEMPEST_WITH_SPOTIFY
    QNetworkAccessManager network;
    SpotifyAuth spotifyAuth(secrets, network);
    SpotifyApi spotifyApi(spotifyAuth, network);
    SpotifyEngine spotifyEngine(spotifyApi);
    PlaybackSwitch playback(web, spotifyEngine, &SpotifyEngine::handles);
#else
    IPlaybackEngine &playback = web;
#endif
    PlaybackController player(playback, settings);
    AudioController audio(playback, settings);
    TrackController tracks(playback, player);
    // The first is whatever mpv takes by itself.
    QVariantList subtitleFonts{QVariantMap{{QStringLiteral("text"), QStringLiteral("Default")}, {QStringLiteral("value"), QString()}}};
    for (const QString &family : QFontDatabase::families()) {
        if (!QFontDatabase::isPrivateFamily(family) && QFontDatabase::isSmoothlyScalable(family))
            subtitleFonts << QVariantMap{{QStringLiteral("text"), family}, {QStringLiteral("value"), family}};
    }
    SubtitleStyleController subtitleStyle(mpvEngine, settings, subtitleFonts);
    StreamController streams(playback, player);
    ChapterController chapters(playback, player);
    PictureController picture(playback, player, settings,
                              arguments.isSet(dataFolder)
                                  ? localData.filePath(QStringLiteral("screenshots"))
                                  : QDir(QStandardPaths::writableLocation(QStandardPaths::PicturesLocation)).filePath(QStringLiteral("TempestPlayer")));
    const DisplayKeeper displayKeeper(player, [](bool on) {
        SetThreadExecutionState(on ? ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED : ES_CONTINUOUS);
    });

    const ArtworkCache artwork(localData.filePath(QStringLiteral("artwork")));
    MediaFiles mediaFiles(artwork);
    VideoProbe videoProbe;
    WindowsFolderWatcher folderWatcher;
    QDir().mkpath(localData.path());
    StoreRunner stores([path = localData.filePath(QStringLiteral("library.db"))] {
        return std::make_unique<SqliteStore>(path, path + QStringLiteral(".backup"));
    });
    LibraryController library({
        .runner = stores,
        .files = mediaFiles,
        .watcher = folderWatcher,
        .artworkUrl = [artwork](const QString &key) { return QUrl::fromLocalFile(artwork.pathFor(key)); },
        .videos = &videoProbe,
        .settings = &settings,
    });
    TagWriter tagWriter;
    TagController tags({
        .runner = stores,
        .files = mediaFiles,
        .writer = tagWriter,
        .artworkUrl = [artwork](const QString &key) { return QUrl::fromLocalFile(artwork.pathFor(key)); },
    });
    QObject::connect(&tags, &TagController::finished, &library, &LibraryController::rescan);
    PlaylistController playlists(stores);
    HistoryController history(stores);
    StatsController stats(stores);
    ArtistController artist(stores);
    VideoController videos(stores);
    AniListClient aniListClient;
    AniList aniList(aniListClient, localData.filePath(QStringLiteral("anime")));
    AniListAccount aniListAccount(aniListClient, secrets, QStringLiteral(TEMPEST_ANILIST_CLIENT_ID));
    AnimeController anime(videos, settings, aniList);
    AnimeSyncController animeSync(anime, videos, settings, aniListAccount);
    QObject::connect(&aniListAccount, &AniListAccount::browserRequested, &app, [](const QUrl &url) { QDesktopServices::openUrl(url); });
    QueueKeeper queueKeeper(player, stores, settings);
    QObject::connect(&library, &LibraryController::libraryChanged, &queueKeeper, &QueueKeeper::refresh);
    DiscordIpc discord(QStringLiteral(TEMPEST_DISCORD_APPLICATION_ID));
    CoverArtArchive coverArchive;
    DeezerCovers covers(coverArchive);
    PresenceController presence(player, discord, settings, [&discord](bool enabled) { discord.setEnabled(enabled); }, {}, &covers);
    LrclibLyrics lyricsFinder({.folder = localData.filePath(QStringLiteral("lyrics"))});
    LyricsController lyrics(player, settings, &readLyrics, lyricsFinder);
    HistoryRecorder recorder(player, stores);
    const VideoProgressKeeper videoProgress(player, stores);
    // TempestTrack, if it is installed. Its data folder keeps the former name, TempestWatch. A test folder of our own never touches the real one.
    const QString watchHome = qEnvironmentVariable("TEMPESTWATCH_HOME");
    TempestWatchFolder watchFolder(!watchHome.isEmpty() || arguments.isSet(dataFolder)
                                       ? watchHome
                                       : QDir(qEnvironmentVariable("LOCALAPPDATA")).filePath(QStringLiteral("TempestWatch")));
    WatchSyncController watchSync(videos, settings, watchFolder);
    // The Tempest themes that every Tempest app shares. A test folder of our own never touches the real one.
    const QString tempestRoot = arguments.isSet(dataFolder) && qEnvironmentVariableIsEmpty("TEMPEST_DIR")
                                    ? QDir(arguments.value(dataFolder)).filePath(QStringLiteral("Tempest"))
                                    : SharedThemeFolder::defaultRoot();
    SharedThemeFolder themeFolder(QStringLiteral("tempestplayer"), tempestRoot, QStringLiteral(":/tempest"));
    // What was played last, for TempestHome (only read there). Switched off in the settings.
    HomeShareController homeShare(stores, settings, tempestRoot);
    QObject::connect(&recorder, &HistoryRecorder::recorded, &homeShare, &HomeShareController::update);
    QObject::connect(&history, &HistoryController::historyChanged, &homeShare, &HomeShareController::update);
    homeShare.update();
    themeFolder.loadFonts();
    themeFolder.watch();
    LookController look(themeFolder, settings);
    LookControllerQml::instance = &look;
    QObject::connect(&videoProgress, &VideoProgressKeeper::finished, &watchSync, &WatchSyncController::addFinished);
    QObject::connect(&library, &LibraryController::playRequested, &player, &PlaybackController::playTracks);
    QObject::connect(&library, &LibraryController::libraryChanged, &playlists, &PlaylistController::reload);
    QObject::connect(&library, &LibraryController::libraryChanged, &history, &HistoryController::reload);
    QObject::connect(&library, &LibraryController::libraryChanged, &artist, &ArtistController::reload);
    QObject::connect(&artist, &ArtistController::playRequested, &player, &PlaybackController::playTracks);
    QObject::connect(&playlists, &PlaylistController::playRequested, &player, &PlaybackController::playTracks);
    QObject::connect(&playlists, &PlaylistController::enqueueRequested, &player, &PlaybackController::enqueue);
    QObject::connect(&history, &HistoryController::playRequested, &player, &PlaybackController::playTracks);
    QObject::connect(&history, &HistoryController::openRequested, &videos, [&videos](const QUrl &file) { videos.open(file); });
    QObject::connect(&library, &LibraryController::libraryChanged, &videos, &VideoController::reload);
    QObject::connect(&videoProgress, &VideoProgressKeeper::settled, &videos, &VideoController::reload);
    QObject::connect(&streams, &StreamController::openRequested, &videos,
                     [&videos](const QUrl &address) { videos.open(address); });
    QObject::connect(&videos, &VideoController::openRequested, &player, &PlaybackController::open);
    QObject::connect(&player, &PlaybackController::mediaChanged, &videos, [&] { videos.setCurrent(player.source()); });
    MangayomiExtensions extensionHost(localData.filePath(QStringLiteral("extensions")));
    StremioAddons stremioAddons(localData.filePath(QStringLiteral("stremio")));
    ExtensionController extensions(extensionHost, settings, &stremioAddons);
    OnlineCast castFinder(aniListClient, {.folder = localData.filePath(QStringLiteral("anime"))});
    CastController cast(castFinder, settings, extensions);
    OnlineRelated relatedFinder(aniListClient, localData.filePath(QStringLiteral("anime")));
    RelatedController related(relatedFinder, &extensions);
    // The library shows them on its own, next to the catalog.
    OnlineRelated seriesRelatedFinder(aniListClient, {});
    RelatedController seriesRelated(seriesRelatedFinder);
    StremioController stremio(stremioAddons);
    QObject::connect(&stremio, &StremioController::addonsChanged, &extensions, &ExtensionController::addonsChanged);
    StreamedEpisodeKeeper streamedEpisodes(player);
    EpisodePresence episodePresence(player, videos, anime, presence);
    QObject::connect(&streamedEpisodes, &StreamedEpisodeKeeper::watched, &animeSync,
                     [&animeSync](const StreamedEpisode &episode) { animeSync.addStreamed(episode); });
    QObject::connect(&streamedEpisodes, &StreamedEpisodeKeeper::watched, &watchSync, &WatchSyncController::addStreamed);
    QObject::connect(&streamedEpisodes, &StreamedEpisodeKeeper::watched, &extensions, &ExtensionController::episodeWatched);
    QObject::connect(&tracks, &TrackController::subtitleChosen, &extensions, &ExtensionController::rememberSubtitle);
    QObject::connect(&extensions, &ExtensionController::playRequested, &videos, [&](const StreamRequest &stream) {
        mpvEngine.prepare(stream);
        streamedEpisodes.expect(stream);
        episodePresence.expect(stream);
        videos.setStreamed(stream.source, extensions.neighbourTitle(-1), extensions.neighbourTitle(+1));
        videos.open(stream.source, stream.title);
    });
    QObject::connect(&streamedEpisodes, &StreamedEpisodeKeeper::watched, &videos, &VideoController::setStreamedSeen);
    QObject::connect(&videos, &VideoController::streamedRequested, &extensions, &ExtensionController::playNeighbour);
    QObject::connect(&player, &PlaybackController::mediaChanged, &extensions, [&] { extensions.setCurrent(player.source()); });
    const QString autoNextKey = QStringLiteral("video.autoNext");
    videos.setAutoNext(settings.value(autoNextKey).toBool(true));
    QObject::connect(&videos, &VideoController::autoNextChanged, &videos, [&settings, &videos, autoNextKey] {
        settings.setValue(autoNextKey, videos.autoNext());
        settings.save();
    });
    QObject::connect(&player, &PlaybackController::finished, &videos, &VideoController::finish);
    QObject::connect(&recorder, &HistoryRecorder::recorded, &history, &HistoryController::reload);
    QObject::connect(&recorder, &HistoryRecorder::recorded, &stats, &StatsController::reload);
    QObject::connect(&stats, &StatsController::playRequested, &player, &PlaybackController::playTracks);
#ifdef TEMPEST_WITH_SPOTIFY
    SpotifyController spotify(spotifyAuth, spotifyApi, spotifyEngine);
    QObject::connect(&spotify, &SpotifyController::playRequested, &player, &PlaybackController::playTracks);
    QObject::connect(&spotify, &SpotifyController::linkRequested, &app, [](const QUrl &url) { QDesktopServices::openUrl(url); });
    QObject::connect(&spotifyAuth, &SpotifyAuth::browserRequested, &app, [](const QUrl &url) { QDesktopServices::openUrl(url); });
    qmlRegisterUncreatableType<SpotifyController>("Tempest.Spotify", 1, 0, "SpotifyController", QStringLiteral("Provided by the application"));
    qmlRegisterUncreatableType<SpotifyItemModel>("Tempest.Spotify", 1, 0, "SpotifyItemModel", QStringLiteral("Provided by the application"));
#endif

    qmlRegisterType<MpvVideoItem>("Tempest.Video", 1, 0, "VideoSurface");
    qmlRegisterUncreatableType<YouTubeEngine>("Tempest.Video", 1, 0, "YouTubeEngine", QStringLiteral("Provided by the application"));
    QQmlApplicationEngine engine;
    auto *motifImages = new MotifImageProvider; // the engine owns it
    motifImages->setParts(look.motifKey(), look.motif());
    QObject::connect(&look, &LookController::motifReplaced, &engine, [&look, motifImages] { motifImages->setParts(look.motifKey(), look.motif()); });
    engine.addImageProvider(QStringLiteral("motif"), motifImages);
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.setInitialProperties({{QStringLiteral("player"), QVariant::fromValue(&player)},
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
                                 {QStringLiteral("stremio"), QVariant::fromValue(&stremio)},
                                 {QStringLiteral("cast"), QVariant::fromValue(&cast)},
                                 {QStringLiteral("related"), QVariant::fromValue(&related)},
                                 {QStringLiteral("seriesRelated"), QVariant::fromValue(&seriesRelated)},
                                 {QStringLiteral("presence"), QVariant::fromValue(&presence)},
                                 {QStringLiteral("tags"), QVariant::fromValue(&tags)},
                                 {QStringLiteral("youtube"), QVariant::fromValue(&youtube)},
#ifdef TEMPEST_WITH_SPOTIFY
                                 {QStringLiteral("spotify"), QVariant::fromValue(&spotify)},
#endif
                                });
    engine.loadFromModule("Tempest.App", "Main");
    if (engine.rootObjects().isEmpty())
        return 1;

    WindowsMediaControls mediaControls(qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst())->winId());
    const MediaControlsLink mediaControlsLink(player, mediaControls,
                                              [artwork](const QString &key) { return artwork.pathFor(key); });

    auto *video = engine.rootObjects().constFirst()->findChild<MpvVideoItem *>(QStringLiteral("videoSurface"));
    Q_ASSERT(video);
    const QStringList files = arguments.positionalArguments();
    if (!files.isEmpty()) {
        // mpv needs the video surface to exist before it opens a video.
        QObject::connect(video, &MpvVideoItem::rendererReady, &videos, [&videos, file = files.constFirst()] {
            videos.open(QUrl::fromUserInput(file, QDir::currentPath(), QUrl::AssumeLocalFile));
        }, Qt::ConnectionType(Qt::QueuedConnection | Qt::SingleShotConnection));
    }
    video->setMpv(mpv);

    const int result = app.exec();
    if (!settings.save())
        qWarning("Could not save the settings");
    return result;
}
