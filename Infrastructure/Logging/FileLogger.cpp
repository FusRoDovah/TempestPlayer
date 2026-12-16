#include "FileLogger.h"

#include "Redaction.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMutex>
#include <QThread>

#include <algorithm>

namespace tempest {
namespace {

struct LoggerState {
    QMutex mutex;
    QFile file;
    FileLoggerOptions options;
    QtMessageHandler previous = nullptr;
    bool installed = false;
};

LoggerState &state()
{
    // Never destroyed: messages may still arrive while the program shuts down.
    static auto *instance = new LoggerState;
    return *instance;
}

QString logPath(const FileLoggerOptions &options, int index)
{
    const QString name = index == 0 ? QStringLiteral("tempest.log")
                                    : QStringLiteral("tempest.%1.log").arg(index);
    return QDir(options.directory).filePath(name);
}

bool openCurrent(LoggerState &s)
{
    s.file.setFileName(logPath(s.options, 0));
    return s.file.open(QIODevice::WriteOnly | QIODevice::Append);
}

void rotate(LoggerState &s)
{
    s.file.close();
    const int oldest = std::max(1, s.options.maxFiles - 1);
    QFile::remove(logPath(s.options, oldest));
    for (int i = oldest - 1; i >= 0; --i)
        QFile::rename(logPath(s.options, i), logPath(s.options, i + 1));
    openCurrent(s);
}

QString levelName(QtMsgType type)
{
    switch (type) {
    case QtDebugMsg: return QStringLiteral("debug");
    case QtInfoMsg: return QStringLiteral("info");
    case QtWarningMsg: return QStringLiteral("warning");
    case QtCriticalMsg: return QStringLiteral("error");
    case QtFatalMsg: return QStringLiteral("fatal");
    }
    return QStringLiteral("unknown");
}

void handleMessage(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
    const QString safeMessage = redactSecrets(message);
    QJsonObject entry{
        {QStringLiteral("time"), QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)},
        {QStringLiteral("level"), levelName(type)},
        {QStringLiteral("category"), QString::fromUtf8(context.category)},
        {QStringLiteral("thread"),
         QString::number(reinterpret_cast<quintptr>(QThread::currentThreadId()))},
        {QStringLiteral("message"), safeMessage},
    };
    const QByteArray line = QJsonDocument(entry).toJson(QJsonDocument::Compact) + '\n';

    LoggerState &s = state();
    QtMessageHandler previous = nullptr;
    {
        // Nothing in this block may log, or it would deadlock.
        QMutexLocker lock(&s.mutex);
        if (s.file.isOpen()) {
            if (s.file.size() > 0 && s.file.size() + line.size() > s.options.maxFileBytes)
                rotate(s);
            s.file.write(line);
            s.file.flush();
        }
        previous = s.previous;
    }
    if (previous)
        previous(type, context, safeMessage);
}

} // namespace

bool FileLogger::install(const FileLoggerOptions &options)
{
    uninstall();
    LoggerState &s = state();
    {
        QMutexLocker lock(&s.mutex);
        s.options = options;
        if (!QDir().mkpath(options.directory) || !openCurrent(s))
            return false;
        s.installed = true;
    }
    const QtMessageHandler previous = qInstallMessageHandler(handleMessage);
    QMutexLocker lock(&s.mutex);
    s.previous = previous;
    return true;
}

void FileLogger::uninstall()
{
    LoggerState &s = state();
    QMutexLocker lock(&s.mutex);
    if (!s.installed)
        return;
    qInstallMessageHandler(s.previous);
    s.previous = nullptr;
    s.installed = false;
    s.file.close();
}

} // namespace tempest
