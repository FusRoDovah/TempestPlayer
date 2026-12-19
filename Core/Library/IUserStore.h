#pragma once

#include "Library/StatsTypes.h"
#include "Library/UserTypes.h"

namespace tempest {

/// What the user made or did: queue, playlists, favorites and history. Each
/// change is complete or does not happen. Tracks whose file is missing are left
/// out of results but keep their place.
class IUserStore {
public:
    virtual ~IUserStore() = default;

    /// In the given order, without unknown IDs.
    virtual QList<TrackItem> tracksById(const QStringList &trackIds) = 0;
    /// In the given order. The result has an empty ID for unknown paths.
    virtual QList<TrackItem> tracksByPath(const QStringList &paths) = 0;

    virtual QStringList queue() = 0;
    virtual void saveQueue(const QStringList &trackIds) = 0;

    virtual QList<PlaylistItem> playlists() = 0;
    virtual QString createPlaylist(const QString &name, const QStringList &trackIds) = 0;
    virtual void renamePlaylist(const QString &playlistId, const QString &name) = 0;
    virtual void deletePlaylist(const QString &playlistId) = 0;
    virtual void movePlaylist(const QString &playlistId, int toIndex) = 0;

    virtual QList<PlaylistEntry> playlistEntries(const QString &playlistId) = 0;
    virtual void addToPlaylist(const QString &playlistId, const QStringList &trackIds) = 0;
    virtual void removeFromPlaylist(const QString &entryId) = 0;
    /// Places the entry before another one, or at the end if that is empty.
    virtual void movePlaylistEntry(const QString &entryId, const QString &beforeEntryId) = 0;

    /// Newest first.
    virtual QList<TrackItem> favorites() = 0;
    virtual void setFavorite(const QString &trackId, bool favorite) = 0;

    /// Newest first.
    virtual QList<HistoryItem> history(const std::optional<MediaKind> &kind, int limit) = 0;
    /// Adds the item, or updates it if the ID exists.
    virtual void saveHistory(const HistoryItem &item) = 0;
    virtual void removeHistory(const QString &historyId) = 0;
    virtual void clearHistory() = 0;
    /// What was played since then, with the given number of top items.
    virtual ListeningStats listeningStats(qint64 sinceMs, int limit) = 0;

    /// Also works for videos outside the library, as long as the history
    /// remembers them.
    virtual VideoProgress videoProgress(const QString &path) = 0;
    /// Does nothing for videos outside the library. A finished video starts
    /// from the beginning next time and stays watched from then on.
    virtual void saveVideoPosition(const QString &path, qint64 positionMs, bool finished) = 0;
    /// Also forgets the position.
    virtual void setWatched(const QString &videoId, bool watched) = 0;

    /// Each track once, the last played first.
    virtual QList<TrackItem> recentlyPlayed(int limit) = 0;
    virtual QList<GroupItem> recentlyAddedAlbums(int limit) = 0;
};

} // namespace tempest
