#include "Controllers/AudioController.h"
#include "Controllers/HistoryController.h"
#include "Controllers/LibraryController.h"
#include "Controllers/PlaybackController.h"
#include "Controllers/PlaylistController.h"
#include "Controllers/TrackController.h"
#include "Controllers/VideoController.h"
#include "FileLogger.h"
#include "JsonSettingsStore.h"
#include "MediaFiles.h"
#include "MpvPlaybackEngine.h"
#include "MpvVideoItem.h"
#include "Services/DisplayKeeper.h"
#include "Services/HistoryRecorder.h"
#include "Services/MediaControlsLink.h"
#include "Services/QueueKeeper.h"
#include "Services/StoreRunner.h"
#include "Services/VideoProgressKeeper.h"
#include "SqliteStore.h"
#include "VideoProbe.h"
#include "WindowsFolderWatcher.h"
#include "WindowsMediaControls.h"

#include <QCommandLineParser>
#include <QDir>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QStandardPaths>

#include <windows.h>
#include <shobjidl_core.h>

using namespace tempest;

int main(int argc, char *argv[])
{
    // libmpv draws with Direct3D 11, so Qt has to use it as well.
    QQuickWindow::setGraphicsApi(QSGRendererInterface::Direct3D11);

    // Identifies the application in the taskbar and the media controls.
    SetCurrentProcessExplicitAppUserModelID(L"TempestPlayer.TempestPlayer");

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
    MpvPlaybackEngine playback(mpv);
    PlaybackController player(playback, settings);
    AudioController audio(playback, settings);
    TrackController tracks(playback, player);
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
    });
    PlaylistController playlists(stores);
    HistoryController history(stores);
    VideoController videos(stores);
    QueueKeeper queueKeeper(player, stores, settings);
    HistoryRecorder recorder(player, stores);
    const VideoProgressKeeper videoProgress(player, stores);
    QObject::connect(&library, &LibraryController::playRequested, &player, &PlaybackController::playTracks);
    QObject::connect(&library, &LibraryController::libraryChanged, &playlists, &PlaylistController::reload);
    QObject::connect(&library, &LibraryController::libraryChanged, &history, &HistoryController::reload);
    QObject::connect(&playlists, &PlaylistController::playRequested, &player, &PlaybackController::playTracks);
    QObject::connect(&playlists, &PlaylistController::enqueueRequested, &player, &PlaybackController::enqueue);
    QObject::connect(&history, &HistoryController::playRequested, &player, &PlaybackController::playTracks);
    QObject::connect(&history, &HistoryController::openRequested, &videos, [&videos](const QUrl &file) { videos.open(file); });
    QObject::connect(&library, &LibraryController::libraryChanged, &videos, &VideoController::reload);
    QObject::connect(&videoProgress, &VideoProgressKeeper::settled, &videos, &VideoController::reload);
    QObject::connect(&videos, &VideoController::openRequested, &player, &PlaybackController::open);
    QObject::connect(&recorder, &HistoryRecorder::recorded, &history, &HistoryController::reload);

    qmlRegisterType<MpvVideoItem>("Tempest.Video", 1, 0, "VideoSurface");
    QQmlApplicationEngine engine;
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.setInitialProperties({{QStringLiteral("player"), QVariant::fromValue(&player)},
                                 {QStringLiteral("library"), QVariant::fromValue(&library)},
                                 {QStringLiteral("playlists"), QVariant::fromValue(&playlists)},
                                 {QStringLiteral("history"), QVariant::fromValue(&history)},
                                 {QStringLiteral("audio"), QVariant::fromValue(&audio)},
                                 {QStringLiteral("tracks"), QVariant::fromValue(&tracks)},
                                 {QStringLiteral("videos"), QVariant::fromValue(&videos)}});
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
