#include "AndroidKeyStore.h"
#include "AndroidMediaControls.h"
#include "AniList.h"
#include "AniListAccount.h"
#include "AniListClient.h"
#include "ArtworkCache.h"
#include "Controllers/AnimeController.h"
#include "Controllers/AnimeSyncController.h"
#include "Controllers/CastController.h"
#include "Controllers/RelatedController.h"
#include "Controllers/ExtensionController.h"
#include "Controllers/LibraryController.h"
#include "Controllers/PlaybackController.h"
#include "Controllers/PlaylistController.h"
#include "Controllers/StremioController.h"
#include "Controllers/SubtitleStyleController.h"
#include "Controllers/TrackController.h"
#include "Controllers/VideoController.h"
#include "FileLogger.h"
#include "JsonSettingsStore.h"
#include "MangayomiExtensions.h"
#include "MediaFiles.h"
#include "MpvPlaybackEngine.h"
#include "MpvVideoSurface.h"
#include "OnlineCast.h"
#include "OnlineRelated.h"
#include "PhoneMedia.h"
#include "PhoneScreen.h"
#include "Services/MediaControlsLink.h"
#include "Services/QueueKeeper.h"
#include "Services/StoreRunner.h"
#include "Services/StreamedEpisodeKeeper.h"
#include "Services/VideoProgressKeeper.h"
#include "SqliteStore.h"
#include "StremioAddons.h"
#include "VideoProbe.h"

#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QStyleHints>

#include <unistd.h>

using namespace tempest;

namespace {

/// Android has no list of fonts that mpv can read, and mpv reads everything in
/// the folder it gets. So this fills one with our font and a few of Android's,
/// and returns those that there are.
QVariantList addSubtitleFonts(MpvPlaybackEngine &playback, const QDir &data)
{
    struct Font {
        QString family;
        QString file;
    };
    const Font fonts[]{
        {QStringLiteral("Ubuntu"), QStringLiteral(":/tempest/Fonts/Ubuntu-Regular.ttf")},
        {QStringLiteral("Roboto"), QStringLiteral("/system/fonts/Roboto-Regular.ttf")},
        {QStringLiteral("Noto Serif"), QStringLiteral("/system/fonts/NotoSerif-Regular.ttf")},
        {QStringLiteral("Droid Sans Mono"), QStringLiteral("/system/fonts/DroidSansMono.ttf")},
        {QStringLiteral("Coming Soon"), QStringLiteral("/system/fonts/ComingSoon.ttf")},
        {QStringLiteral("Dancing Script"), QStringLiteral("/system/fonts/DancingScript-Regular.ttf")},
    };
    const QDir folder(data.filePath(QStringLiteral("subtitle-fonts")));
    folder.mkpath(QStringLiteral("."));
    QVariantList choices;
    for (const Font &font : fonts) {
        const QString file = folder.filePath(QFileInfo(font.file).fileName());
        if (!QFile::exists(file) && !QFile::copy(font.file, file))
            continue; // Not every phone has all of them.
        choices << QVariantMap{{QStringLiteral("text"), font.family},
                               {QStringLiteral("value"), font.family},
                               {QStringLiteral("file"), QUrl::fromLocalFile(file)}};
    }
    if (choices.isEmpty())
        qWarning("Could not store the fonts for subtitles");
    playback.setSubtitleFonts(folder.path());
    return choices;
}

/// Nothing is watched: the app looks again whenever it comes to the front.
class NoFolderWatcher final : public IFolderWatcher {
public:
    void watch(const QStringList &) override {}
};

int run(int argc, char *argv[])
{
    // libmpv draws with OpenGL here, so Qt has to use it as well.
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
    QGuiApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("TempestPlayer"));
    QCoreApplication::setApplicationVersion(QStringLiteral(TEMPEST_VERSION));
    app.styleHints()->setColorScheme(Qt::ColorScheme::Dark); // Light symbols in the status bar.
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    // Only this app can read these folders.
    const QDir data(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation));
    if (!FileLogger::install({.directory = data.filePath(QStringLiteral("logs"))}))
        qWarning("Could not open the log file; continuing without it");
    qInfo("TempestPlayer %s started", TEMPEST_VERSION);
    JsonSettingsStore settings(data.filePath(QStringLiteral("settings.json")));
    settings.load();

    const MpvHandle mpv = createMpv();
    if (!mpv)
        return 1;
    MpvPlaybackEngine playback(mpv);
    const QVariantList subtitleFonts = addSubtitleFonts(playback, data);
    SubtitleStyleController subtitleStyle(playback, settings, subtitleFonts);
    PlaybackController player(playback, settings);
    TrackController tracks(playback, player);
    // Films and series often come with several languages: the one chosen last, then English.
    const QString languageKey = QStringLiteral("playback.audioLanguage");
    const auto preferAudio = [&] {
        QStringList languages{settings.value(languageKey).toString(), QStringLiteral("en"), QStringLiteral("eng")};
        languages.removeAll(QString());
        playback.setAudioLanguages(languages);
    };
    preferAudio();
    QObject::connect(&tracks, &TrackController::audioLanguageChosen, &playback, [&](const QString &language) {
        settings.setValue(languageKey, language);
        preferAudio();
    });

    StoreRunner stores([path = data.filePath(QStringLiteral("library.db"))] {
        return std::make_unique<SqliteStore>(path, path + QStringLiteral(".backup"));
    });
    VideoController videos(stores);
    QObject::connect(&videos, &VideoController::openRequested, &player, &PlaybackController::open);
    QObject::connect(&player, &PlaybackController::mediaChanged, &videos, [&] { videos.setCurrent(player.source()); });
    QObject::connect(&player, &PlaybackController::finished, &videos, &VideoController::finish);
    const QString autoNextKey = QStringLiteral("video.autoNext");
    videos.setAutoNext(settings.value(autoNextKey).toBool(true));
    QObject::connect(&videos, &VideoController::autoNextChanged, &videos, [&] { settings.setValue(autoNextKey, videos.autoNext()); });

    AndroidKeyStore secrets(data.filePath(QStringLiteral("secrets")));
    AniListClient aniListClient;
    AniList aniList(aniListClient, data.filePath(QStringLiteral("anime")));
    AniListAccount aniListAccount(aniListClient, secrets, QStringLiteral(TEMPEST_ANILIST_CLIENT_ID));
    AnimeController anime(videos, settings, aniList);
    AnimeSyncController animeSync(anime, videos, settings, aniListAccount);
    QObject::connect(&aniListAccount, &AniListAccount::browserRequested, &app, [](const QUrl &url) { QDesktopServices::openUrl(url); });

    MangayomiExtensions extensionHost(data.filePath(QStringLiteral("extensions")));
    StremioAddons stremioAddons(data.filePath(QStringLiteral("stremio")));
    ExtensionController extensions(extensionHost, settings, &stremioAddons);
    OnlineCast castFinder(aniListClient, {.folder = data.filePath(QStringLiteral("anime"))});
    CastController cast(castFinder, settings, extensions);
    OnlineRelated relatedFinder(aniListClient, data.filePath(QStringLiteral("anime")));
    RelatedController related(relatedFinder, &extensions);
    StremioController stremio(stremioAddons);
    QObject::connect(&stremio, &StremioController::addonsChanged, &extensions, &ExtensionController::addonsChanged);
    StreamedEpisodeKeeper streamedEpisodes(player);
    QObject::connect(&streamedEpisodes, &StreamedEpisodeKeeper::watched, &animeSync, &AnimeSyncController::addStreamed);
    QObject::connect(&streamedEpisodes, &StreamedEpisodeKeeper::watched, &extensions, &ExtensionController::episodeWatched);
    QObject::connect(&streamedEpisodes, &StreamedEpisodeKeeper::watched, &videos, &VideoController::setStreamedSeen);
    QObject::connect(&tracks, &TrackController::subtitleChosen, &extensions, &ExtensionController::rememberSubtitle);
    QObject::connect(&extensions, &ExtensionController::playRequested, &videos, [&](const StreamRequest &stream) {
        playback.prepare(stream);
        streamedEpisodes.expect(stream);
        videos.setStreamed(stream.source, extensions.neighbourTitle(-1), extensions.neighbourTitle(+1));
        videos.open(stream.source, stream.title);
    });
    QObject::connect(&videos, &VideoController::streamedRequested, &extensions, &ExtensionController::playNeighbour);
    QObject::connect(&player, &PlaybackController::mediaChanged, &extensions, [&] { extensions.setCurrent(player.source()); });

    // The user's own music and videos.
    const ArtworkCache artwork(data.filePath(QStringLiteral("artwork")));
    MediaFiles mediaFiles(artwork);
    VideoProbe videoProbe;
    NoFolderWatcher folderWatcher;
    LibraryController library({
        .runner = stores,
        .files = mediaFiles,
        .watcher = folderWatcher,
        .artworkUrl = [artwork](const QString &key) { return QUrl::fromLocalFile(artwork.pathFor(key)); },
        .videos = &videoProbe,
        .settings = &settings,
    });
    PlaylistController playlists(stores);
    QueueKeeper queueKeeper(player, stores, settings);
    const VideoProgressKeeper videoProgress(player, stores);
    QObject::connect(&library, &LibraryController::playRequested, &player, &PlaybackController::playTracks);
    QObject::connect(&library, &LibraryController::libraryChanged, &playlists, &PlaylistController::reload);
    QObject::connect(&library, &LibraryController::libraryChanged, &videos, &VideoController::reload);
    QObject::connect(&library, &LibraryController::libraryChanged, &queueKeeper, &QueueKeeper::refresh);
    QObject::connect(&playlists, &PlaylistController::playRequested, &player, &PlaybackController::playTracks);
    QObject::connect(&playlists, &PlaylistController::enqueueRequested, &player, &PlaybackController::enqueue);
    QObject::connect(&videoProgress, &VideoProgressKeeper::settled, &videos, &VideoController::reload);
    PhoneMedia media;
    const auto lookAtPhone = [&] {
        const QString chosenKey = QStringLiteral("library.foldersChosen");
        if ((media.music() || media.videos()) && !settings.value(chosenKey).toBool()) {
            settings.setValue(chosenKey, true);
            for (const QString &folder : media.usualFolders())
                library.addFolder(QUrl::fromLocalFile(folder));
        }
        library.rescan();
    };
    QObject::connect(&media, &PhoneMedia::changed, &library, lookAtPhone);
    lookAtPhone();
    QObject::connect(&app, &QGuiApplication::applicationStateChanged, &library, [&](Qt::ApplicationState state) {
        if (state == Qt::ApplicationActive)
            library.rescan();
    });
    AndroidMediaControls mediaControls;
    const MediaControlsLink mediaControlsLink(player, mediaControls, [artwork](const QString &key) { return artwork.pathFor(key); });

    // Nobody sees the picture while another app is in front. Music plays on.
    QObject::connect(&app, &QGuiApplication::applicationStateChanged, &player, [&](Qt::ApplicationState state) {
        if (state == Qt::ApplicationSuspended) {
            if (player.trackId().isEmpty())
                playback.pause();
            settings.save();
        }
    });

    // Android ends the app without a word, often songs after it left the screen.
    QObject::connect(player.queue(), &PlayQueue::currentIndexChanged, &app, [&] { settings.save(); });

    PhoneScreen screen;
    qmlRegisterType<MpvVideoSurface>("Tempest.Video", 1, 0, "VideoSurface");
    QQmlApplicationEngine engine;
    engine.setInitialProperties({
        {QStringLiteral("player"), QVariant::fromValue(&player)},
        {QStringLiteral("library"), QVariant::fromValue(&library)},
        {QStringLiteral("playlists"), QVariant::fromValue(&playlists)},
        {QStringLiteral("media"), QVariant::fromValue(&media)},
        {QStringLiteral("tracks"), QVariant::fromValue(&tracks)},
        {QStringLiteral("subtitleStyle"), QVariant::fromValue(&subtitleStyle)},
        {QStringLiteral("videos"), QVariant::fromValue(&videos)},
        {QStringLiteral("animeSync"), QVariant::fromValue(&animeSync)},
        {QStringLiteral("extensions"), QVariant::fromValue(&extensions)},
        {QStringLiteral("stremio"), QVariant::fromValue(&stremio)},
        {QStringLiteral("cast"), QVariant::fromValue(&cast)},
        {QStringLiteral("related"), QVariant::fromValue(&related)},
        {QStringLiteral("phone"), QVariant::fromValue(&screen)},
    });
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("Tempest.Mobile", "Main");
    if (engine.rootObjects().isEmpty())
        return 1;
    if (auto *surface = engine.rootObjects().constFirst()->findChild<MpvVideoSurface *>()) {
        QObject::connect(surface, &MpvVideoSurface::rendererFailed, &app, [] { qCritical("There is no picture"); });
        surface->setMpv(mpv);
    }
    const int result = QGuiApplication::exec();
    settings.save();
    return result;
}

} // namespace

int main(int argc, char *argv[])
{
    // Without cleaning up what is static: Android's threads that draw still use it.
    _exit(run(argc, argv));
}
