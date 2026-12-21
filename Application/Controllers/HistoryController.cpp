#include "HistoryController.h"

#include "Services/StoreRunner.h"

#include <QDateTime>

#include <algorithm>

namespace tempest {
namespace {

constexpr int kHistoryLimit = 500;
constexpr int kRecentLimit = 12;

enum Role {
    TitleRole = Qt::UserRole,
    SubtitleRole,
    VideoRole,
    StartedAtRole,
    EndPositionRole,
    DurationRole,
    ProgressRole,
    PlayableRole,
    ArtistsRole,
};

} // namespace

QVariant HistoryListModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};
    const HistoryItem &item = m_items.at(index.row());
    switch (role) {
    case TitleRole: return item.title;
    case SubtitleRole: return item.subtitle;
    case VideoRole: return item.kind == MediaKind::Video;
    case StartedAtRole: return QDateTime::fromMSecsSinceEpoch(item.startedAtMs);
    case EndPositionRole: return item.endPositionMs;
    case DurationRole: return item.durationMs;
    case ArtistsRole: return item.artists;
    case ProgressRole:
        if (item.completed)
            return 1.0;
        return item.durationMs > 0 ? std::clamp(double(item.endPositionMs) / double(item.durationMs), 0.0, 1.0) : 0.0;
    case PlayableRole: return !item.trackId.isEmpty() || !item.path.isEmpty();
    }
    return {};
}

QHash<int, QByteArray> HistoryListModel::roleNames() const
{
    return {
        {TitleRole, "title"},
        {SubtitleRole, "subtitle"},
        {VideoRole, "isVideo"},
        {StartedAtRole, "startedAt"},
        {EndPositionRole, "endPosition"},
        {DurationRole, "durationMs"},
        {ProgressRole, "progress"},
        {PlayableRole, "playable"},
        {ArtistsRole, "artists"},
    };
}

HistoryController::HistoryController(StoreRunner &runner, QObject *parent) : QObject(parent), m_runner(runner)
{
    reload();
}

void HistoryController::setFilter(Filter filter)
{
    if (filter == m_filter)
        return;
    m_filter = filter;
    emit filterChanged();
    reload();
}

void HistoryController::reload()
{
    struct Content {
        QList<HistoryItem> items;
        QList<TrackItem> tracks;
        QList<GroupItem> albums;
    };
    std::optional<MediaKind> kind;
    if (m_filter != All)
        kind = m_filter == Videos ? MediaKind::Video : MediaKind::Music;
    m_runner.query(
        this,
        [kind](IStore &store) {
            return Content{store.user().history(kind, kHistoryLimit), store.user().recentlyPlayed(kRecentLimit),
                           store.user().recentlyAddedAlbums(kRecentLimit)};
        },
        [this, filter = m_filter](const Content &content) {
            if (filter != m_filter)
                return;
            m_items.setItems(content.items);
            m_recentTracks.setItems(content.tracks);
            m_recentAlbums.setItems(content.albums);
        });
}

void HistoryController::play(int row)
{
    if (row < 0 || row >= m_items.items().size())
        return;
    const HistoryItem item = m_items.items().at(row);
    m_runner.query(
        this,
        [id = item.trackId](IStore &store) { return store.user().tracksById({id}); },
        [this, item](const QList<TrackItem> &tracks) {
            if (!tracks.isEmpty())
                emit playRequested(tracks, 0);
            else if (!item.path.isEmpty())
                emit openRequested(item.path.startsWith(u"https://") ? QUrl(item.path) : QUrl::fromLocalFile(item.path));
        });
}

void HistoryController::playRecent(int row)
{
    if (row >= 0 && row < m_recentTracks.items().size())
        emit playRequested(m_recentTracks.items(), row);
}

void HistoryController::remove(int row)
{
    if (row < 0 || row >= m_items.items().size())
        return;
    m_runner.write(
        this,
        [id = m_items.items().at(row).id](IStore &store) {
            store.user().removeHistory(id);
            return true;
        },
        [this](bool) {
            reload();
            emit historyChanged();
        });
}

void HistoryController::clear()
{
    m_runner.write(
        this,
        [](IStore &store) {
            store.user().clearHistory();
            return true;
        },
        [this](bool) {
            reload();
            emit historyChanged();
        });
}

} // namespace tempest
