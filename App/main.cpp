#include "Controllers/PlaybackController.h"
#include "FileLogger.h"
#include "JsonSettingsStore.h"
#include "MpvPlaybackEngine.h"
#include "MpvVideoItem.h"

#include <QCommandLineParser>
#include <QDir>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QStandardPaths>

using namespace tempest;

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
    arguments.process(app);

    const QDir localData(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation));
    if (!FileLogger::install({.directory = localData.filePath(QStringLiteral("logs"))}))
        qWarning("Could not open the log file; continuing without it");
    qInfo("TempestPlayer %s started", TEMPEST_VERSION);

    const QDir roamingData(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    JsonSettingsStore settings(roamingData.filePath(QStringLiteral("settings.json")));
    if (settings.load() == JsonSettingsStore::LoadStatus::Recovered)
        qWarning("The settings file was damaged; a copy was kept and defaults are used");

    const MpvHandle mpv = createMpv();
    if (!mpv)
        return 1;
    MpvPlaybackEngine playback(mpv);
    PlaybackController player(playback, settings);

    qmlRegisterType<MpvVideoItem>("Tempest.Video", 1, 0, "VideoSurface");
    QQmlApplicationEngine engine;
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.setInitialProperties({{QStringLiteral("player"), QVariant::fromValue(&player)}});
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
