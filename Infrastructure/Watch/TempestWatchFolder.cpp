#include "TempestWatchFolder.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QSaveFile>

namespace tempest {
namespace {

constexpr int kFormat = 1;
constexpr qint64 kLargest = 64 * 1024 * 1024;

QJsonObject read(const QString &path)
{
    QFile file(path);
    if (file.size() > kLargest || !file.open(QIODevice::ReadOnly))
        return {};
    const QJsonObject content = QJsonDocument::fromJson(file.readAll()).object();
    return content.value(u"format").toInt() == kFormat ? content : QJsonObject();
}

QStringList textsOf(const QJsonValue &list)
{
    QStringList result;
    for (const QJsonValue &value : list.toArray()) {
        if (value.isString())
            result.append(value.toString());
    }
    return result;
}

bool write(const QString &path, const QJsonObject &content)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    file.write(QJsonDocument(content).toJson(QJsonDocument::Compact));
    return file.commit();
}

} // namespace

TempestWatchFolder::TempestWatchFolder(const QString &dataFolder, QObject *parent)
    : IWatchTracker(parent), m_data(dataFolder), m_folder(QDir(dataFolder).filePath(QStringLiteral("TempestPlayer")))
{
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &TempestWatchFolder::look);
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, &TempestWatchFolder::look);
}

bool TempestWatchFolder::isInstalled() const
{
    return !m_data.isEmpty() && QFileInfo(QDir(m_data).filePath(QStringLiteral("library.db"))).isFile();
}

void TempestWatchFolder::setConnected(bool connected)
{
    if (!m_watcher.directories().isEmpty())
        m_watcher.removePaths(m_watcher.directories());
    if (!connected) {
        QFile::remove(QDir(m_folder).filePath(QStringLiteral("library.json")));
        return;
    }
    if (!isInstalled() || !QDir().mkpath(QDir(m_folder).filePath(QStringLiteral("notes"))))
        return;
    m_watcher.addPath(m_folder);
    look();
}

void TempestWatchFolder::look()
{
    const QDateTime changed = QFileInfo(QDir(m_folder).filePath(QStringLiteral("watched.json"))).lastModified();
    if (changed == m_seen)
        return;
    m_seen = changed;
    emit watchedChanged();
}

void TempestWatchFolder::send(const QList<WatchedVideo> &videos, const std::optional<QDateTime> &at)
{
    if (videos.isEmpty())
        return;
    QJsonArray list;
    for (const WatchedVideo &video : videos) {
        QJsonObject entry{{QStringLiteral("finished"), video.finished}};
        if (!video.path.isEmpty()) {
            entry.insert(QStringLiteral("path"), QDir::toNativeSeparators(video.path));
        } else {
            entry.insert(QStringLiteral("title"), video.series);
            entry.insert(QStringLiteral("number"), video.number);
            if (video.season > 0)
                entry.insert(QStringLiteral("season"), video.season);
        }
        list.append(entry);
    }
    QJsonObject note{{QStringLiteral("format"), kFormat}, {QStringLiteral("app"), QStringLiteral("TempestPlayer")},
                     {QStringLiteral("videos"), list}};
    if (at)
        note.insert(QStringLiteral("at"), at->toUTC().toString(Qt::ISODate));
    // In the order they were written; TempestTrack reads them sorted by name.
    const QString name = QStringLiteral("%1-%2.json")
                             .arg(QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyyMMddHHmmsszzz")))
                             .arg(QRandomGenerator::global()->generate(), 8, 16, QLatin1Char('0'));
    const QString notes = QDir(m_folder).filePath(QStringLiteral("notes"));
    if (!QDir().mkpath(notes) || !write(QDir(notes).filePath(name), note))
        qWarning("TempestTrack could not be told what was watched");
}

WatchLinkState TempestWatchFolder::state() const
{
    const QJsonObject content = read(QDir(m_folder).filePath(QStringLiteral("library.json")));
    if (content.isEmpty())
        return {};
    return {.videos = textsOf(content.value(u"videos")), .sent = textsOf(content.value(u"sent")),
            .taken = textsOf(content.value(u"taken")), .known = true};
}

void TempestWatchFolder::setState(const WatchLinkState &state)
{
    if (!QDir(m_folder).exists())
        return;
    const QJsonObject content{{QStringLiteral("format"), kFormat},
                              {QStringLiteral("videos"), QJsonArray::fromStringList(state.videos)},
                              {QStringLiteral("sent"), QJsonArray::fromStringList(state.sent)},
                              {QStringLiteral("taken"), QJsonArray::fromStringList(state.taken)}};
    if (!write(QDir(m_folder).filePath(QStringLiteral("library.json")), content))
        qWarning("TempestTrack could not be told about the video library");
}

QStringList TempestWatchFolder::watched() const
{
    return textsOf(read(QDir(m_folder).filePath(QStringLiteral("watched.json"))).value(u"videos"));
}

} // namespace tempest
