#pragma once

#include "Database.h"
#include "Library/IUserStore.h"

namespace tempest {

class SqliteUserStore final : public IUserStore {
public:
    /// The database must have the current schema and outlive the store.
    explicit SqliteUserStore(Database &database) : m_db(database) {}

    QList<TrackItem> tracksById(const QStringList &trackIds) override;
    QList<TrackItem> tracksByPath(const QStringList &paths) override;

    QStringList queue() override;
    void saveQueue(const QStringList &trackIds) override;

    QList<PlaylistItem> playlists() override;
    QString createPlaylist(const QString &name, const QStringList &trackIds) override;
    void renamePlaylist(const QString &playlistId, const QString &name) override;
    void deletePlaylist(const QString &playlistId) override;
    void movePlaylist(const QString &playlistId, int toIndex) override;

    QList<PlaylistEntry> playlistEntries(const QString &playlistId) override;
    void addToPlaylist(const QString &playlistId, const QStringList &trackIds) override;
    void removeFromPlaylist(const QString &entryId) override;
    void movePlaylistEntry(const QString &entryId, const QString &beforeEntryId) override;

    QList<TrackItem> favorites() override;
    void setFavorite(const QString &trackId, bool favorite) override;

    QList<HistoryItem> history(const std::optional<MediaKind> &kind, int limit) override;
    void saveHistory(const HistoryItem &item) override;
    void removeHistory(const QString &historyId) override;
    void clearHistory() override;
    ListeningStats listeningStats(qint64 sinceMs, int limit) override;

    VideoProgress videoProgress(const QString &path) override;
    void saveVideoPosition(const QString &path, qint64 positionMs, bool finished) override;
    void setWatched(const QString &videoId, bool watched) override;
    QList<TrackItem> recentlyPlayed(int limit) override;
    QList<GroupItem> recentlyAddedAlbums(int limit) override;

private:
    QStringList playlistIds();
    /// Empty if the path is not a video in the library.
    QString videoId(const QString &path);
    void savePosition(const QString &videoId, qint64 positionMs, bool watched);
    void appendEntries(const QString &playlistId, const QStringList &trackIds);
    void touchPlaylist(const QString &playlistId);
    /// Notes the change for a later sync, replacing an older note on the row.
    void recordChange(const QString &table, const QString &rowId, bool deleted = false);

    Database &m_db;
};

/// Returns a text that sorts between the two. An empty `before` means the
/// start and an empty `after` the end.
QString rankBetween(const QString &before, const QString &after);

} // namespace tempest
