#include "FileLogger.h"

#include <QCoreApplication>
#include <QDir>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QStandardPaths>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("TempestPlayer"));
    QCoreApplication::setApplicationVersion(QStringLiteral(TEMPEST_VERSION));

    const QDir localData(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation));
    if (!tempest::FileLogger::install({.directory = localData.filePath(QStringLiteral("logs"))}))
        qWarning("Could not open the log file; continuing without it");
    qInfo("TempestPlayer %s started", TEMPEST_VERSION);

    QQmlApplicationEngine engine;
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("Tempest.App", "Main");

    return app.exec();
}
