#include "Controllers/HomeShareController.h"

#include "Services/StoreRunner.h"

#include <QDir>
#include <QFileInfo>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>

#include <algorithm>

namespace tempest {
namespace {

const QString kEnabledKey = QStringLiteral("home.share");
constexpr int kMostItems = 30;

QString stamp(const QDateTime &moment)
{
    return moment.toUTC().toString(Qt::ISODate); // 2026-12-21T12:00:00Z
}

} // namespace

HomeShareController::HomeShareController(StoreRunner &runner, ISettingsStore &settings, const QString &folder, QObject *parent)
    : QObject(parent), m_runner(runner), m_settings(settings), m_folder(folder),
      m_enabled(settings.value(kEnabledKey, true).toBool())
{
}

void HomeShareController::setEnabled(bool enabled)
{
    if (enabled == m_enabled)
        return;
    m_enabled = enabled;
    m_settings.setValue(kEnabledKey, enabled);
    m_settings.save();
    emit changed();
    update();
}

QString HomeShareController::file() const
{
    return QDir(m_folder).filePath(QStringLiteral("activity/tempestplayer.json"));
}

void HomeShareController::update()
{
    if (!m_enabled) {
        m_last.clear();
        QFile::remove(file());
        return;
    }
    m_runner.query(
        this, [](IStore &store) { return store.user().history(std::nullopt, kMostItems); },
        [this](const QList<HistoryItem> &items) {
            if (m_enabled)
                write(items);
        });
}

QJsonObject HomeShareController::activity(const QList<HistoryItem> &items, const QDateTime &now)
{
    QJsonArray list;
    for (const HistoryItem &item : items) {
        if (item.title.isEmpty())
            continue;
        QJsonObject entry{
            {QStringLiteral("kind"), item.kind == MediaKind::Video ? QStringLiteral("video") : QStringLiteral("track")},
            {QStringLiteral("title"), item.title.left(300)},
            {QStringLiteral("subtitle"), item.subtitle.left(300)},
            {QStringLiteral("at"), stamp(QDateTime::fromMSecsSinceEpoch(item.startedAtMs))},
        };
        if (item.completed)
            entry.insert(QStringLiteral("progress"), 1.0);
        else if (item.durationMs > 0)
            entry.insert(QStringLiteral("progress"),
                         std::clamp(double(item.endPositionMs) / double(item.durationMs), 0.0, 1.0));
        // Only files on this computer: Home opens them with Player. Web addresses stay here.
        if (!item.path.isEmpty() && QDir::isAbsolutePath(item.path) && !item.path.contains(QStringLiteral("://")))
            entry.insert(QStringLiteral("path"), QDir::toNativeSeparators(item.path));
        list.append(entry);
    }
    return {{QStringLiteral("activityFile"), 1},
            {QStringLiteral("app"), QStringLiteral("tempestplayer")},
            {QStringLiteral("updatedAt"), stamp(now)},
            {QStringLiteral("items"), list}};
}

void HomeShareController::write(const QList<HistoryItem> &items)
{
    QJsonObject content = activity(items, QDateTime::currentDateTimeUtc());
    const QByteArray compared = QJsonDocument(content.value(QStringLiteral("items")).toArray()).toJson(QJsonDocument::Compact);
    if (compared == m_last && QFile::exists(file()))
        return;
    QDir().mkpath(QFileInfo(file()).absolutePath());
    QSaveFile out(file());
    if (!out.open(QIODevice::WriteOnly))
        return;
    out.write(QJsonDocument(content).toJson(QJsonDocument::Indented));
    if (out.commit())
        m_last = compared;
}

} // namespace tempest
