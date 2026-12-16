#include "Controllers/LibraryController.h"
#include "Controllers/PlaybackController.h"
#include "FileLogger.h"
#include "JsonSettingsStore.h"
#include "MediaFiles.h"
#include "Migrator.h"
#include "MpvPlaybackEngine.h"
#include "MpvVideoItem.h"
#include "SqliteLibraryStore.h"
#include "WindowsFolderWatcher.h"

#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QStandardPaths>

using namespace tempest;

namespace {

std::unique_ptr<ILibraryStore> openLibrary(const QString &path)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    {
        Database database(path);
        migrate(database, builtInMigrations(), path + QStringLiteral(".backup"));
    }
    return std::make_unique<SqliteLibraryStore>(path);
}

} // namespace

int main(int argc, char *argv[])
{
    // libmpv draws with Direct3D 11, so Qt has to use it as well.
    QQuickWindow::setGraphicsApi(QSGRendererInterface::Direct3D11);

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

    const ArtworkCache artwork(localData.filePath(QStringLiteral("artwork")));
    MediaFiles mediaFiles(artwork);
    WindowsFolderWatcher folderWatcher;
    LibraryController library({
        .openStore = [path = localData.filePath(QStringLiteral("library.db"))] { return openLibrary(path); },
        .files = mediaFiles,
        .watcher = folderWatcher,
        .artworkUrl = [artwork](const QString &key) { return QUrl::fromLocalFile(artwork.pathFor(key)); },
    });
    QObject::connect(&library, &LibraryController::playRequested, &player, &PlaybackController::playTracks);

    qmlRegisterType<MpvVideoItem>("Tempest.Video", 1, 0, "VideoSurface");
    QQmlApplicationEngine engine;
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.setInitialProperties({{QStringLiteral("player"), QVariant::fromValue(&player)},
                                 {QStringLiteral("library"), QVariant::fromValue(&library)}});
    engine.loadFromModule("Tempest.App", "Main");
    if (engine.rootObjects().isEmpty())
        return 1;

    auto *video = engine.rootObjects().constFirst()->findChild<MpvVideoItem *>(QStringLiteral("videoSurface"));
    Q_ASSERT(video);
    const QStringList files = arguments.positionalArguments();
    if (!files.isEmpty()) {
        // mpv needs the video surface to exist before it opens a video.
        QObject::connect(video, &MpvVideoItem::rendererReady, &player, [&player, file = files.constFirst()] {
            player.open(QUrl::fromUserInput(file, QDir::currentPath(), QUrl::AssumeLocalFile));
        }, Qt::ConnectionType(Qt::QueuedConnection | Qt::SingleShotConnection));
    }
    video->setMpv(mpv);

    const int result = app.exec();
    if (!settings.save())
        qWarning("Could not save the settings");
    return result;
}
