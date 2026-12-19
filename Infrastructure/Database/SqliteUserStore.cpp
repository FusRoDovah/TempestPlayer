#include "SqliteUserStore.h"

#include "Models/EntityId.h"
#include "TrackQuery.h"

#include <QDateTime>

#include <algorithm>

namespace tempest {
namespace {

// In the order SQLite sorts them.
constexpr QLatin1StringView kDigits("0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz");
constexpr int kBase = 62;

int digitValue(QChar digit)
{
    return static_cast<int>(std::max<qsizetype>(0, kDigits.indexOf(digit)));
}

qint64 now()
{
    return QDateTime::currentMSecsSinceEpoch();
}

void bindText(Statement &statement, int index, const QString &text)
{
    if (text.isEmpty())
        statement.bindNull(index);
    else
        statement.bind(index, text);
}

QString kindName(MediaKind kind)
{
    return kind == MediaKind::Video ? QStringLiteral("video") : QStringLiteral("music");
}

} // namespace

QString rankBetween(const QString &before, const QString &after)
{
    if (after.isEmpty()) {
        // Lists mostly grow at the end. Counting up keeps ranks short.
        constexpr int width = 4;
        qint64 number = 0;
        for (int i = 0; i < width; ++i)
            number = number * kBase + (i < before.size() ? digitValue(before.at(i)) : 0);
        ++number;
        if (number % kBase == 0) // Nothing would fit before a rank ending in zero.
            ++number;
        QString rank(width, u'0');
        for (int i = width - 1; i >= 0; --i, number /= kBase)
            rank[i] = kDigits.at(number % kBase);
        if (number == 0)
            return rank;
    }
    QString rank;
    bool bounded = !after.isEmpty();
    for (qsizetype i = 0;; ++i) {
        const int low = i < before.size() ? digitValue(before.at(i)) : 0;
        const int high = bounded && i < after.size() ? digitValue(after.at(i)) : kBase;
        if (high - low > 1)
            return rank + kDigits.at((low + high) / 2);
        rank += kDigits.at(low);
        if (high > low)
            bounded = false;
    }
}

void SqliteUserStore::recordChange(const QString &table, const QString &rowId, bool deleted)
{
    m_db.prepare(QStringLiteral(
        "INSERT OR REPLACE INTO sync_changes(table_name, row_id, field_group, op, revision, changed_at) "
        "VALUES (?1, ?2, 'all', ?3, "
        "ifnull((SELECT revision FROM sync_changes WHERE table_name = ?1 AND row_id = ?2 AND field_group = 'all'), 0) + 1, ?4)"))
        .bind(1, table).bind(2, rowId).bind(3, deleted ? QStringLiteral("delete") : QStringLiteral("upsert"))
        .bind(4, now()).step();
}

QList<TrackItem> SqliteUserStore::tracksById(const QStringList &trackIds)
{
    QList<TrackItem> result;
    Statement rows = m_db.prepare(selectTracks() + QStringLiteral("WHERE t.id = ?"));
    for (const QString &id : trackIds) {
        if (rows.bind(1, id).step())
            result.append(readTrack(rows));
        rows.reset();
    }
    return result;
}

QList<TrackItem> SqliteUserStore::tracksByPath(const QStringList &paths)
{
    QList<TrackItem> result;
    Statement rows = m_db.prepare(selectTracks() + QStringLiteral(
        "WHERE t.id = (SELECT entity_id FROM media_files WHERE path_key = ? AND missing_since IS NULL)"));
    for (const QString &path : paths) {
        result.append(rows.bind(1, pathKey(path)).step() ? readTrack(rows) : TrackItem());
        rows.reset();
    }
    return result;
}

QStringList SqliteUserStore::queue()
{
    QStringList ids;
    Statement rows = m_db.prepare(QStringLiteral("SELECT entity_id FROM queue_items ORDER BY position"));
    while (rows.step())
        ids.append(rows.text(0));
    return ids;
}

void SqliteUserStore::saveQueue(const QStringList &trackIds)
{
    Transaction transaction(m_db);
    m_db.execute(QStringLiteral("DELETE FROM queue_items"));
    Statement insert = m_db.prepare(QStringLiteral(
        "INSERT INTO queue_items(position, entity_id) SELECT ?, id FROM entities WHERE id = ?"));
    for (qint64 i = 0; i < trackIds.size(); ++i) {
        insert.bind(1, i).bind(2, trackIds.at(i)).step();
        insert.reset();
    }
    transaction.commit();
}

QList<PlaylistItem> SqliteUserStore::playlists()
{
    QList<PlaylistItem> result;
    Statement rows = m_db.prepare(QStringLiteral(
        "SELECT p.id, p.name, count(f.id), ifnull(sum(CASE WHEN f.id IS NOT NULL THEN t.duration_ms END), 0), "
        "  CASE WHEN min(f.audio_codec) = max(f.audio_codec) THEN min(f.audio_codec) END "
        "FROM playlists p JOIN entities e ON e.id = p.id "
        "LEFT JOIN playlist_entries x ON x.playlist_id = p.id AND x.deleted_at IS NULL "
        "LEFT JOIN tracks t ON t.id = x.entity_id "
        "LEFT JOIN media_files f ON f.id = (SELECT c.id FROM media_files c WHERE c.entity_id = t.id "
        "  AND c.missing_since IS NULL ORDER BY c.bit_depth DESC, c.bitrate DESC, c.path_key LIMIT 1) "
        "WHERE e.deleted_at IS NULL GROUP BY p.id ORDER BY p.sort_order, p.id"));
    while (rows.step()) {
        result.append({
            .id = rows.text(0),
            .name = rows.text(1),
            .codec = rows.text(4),
            .trackCount = static_cast<int>(rows.integer(2)),
            .durationMs = rows.integer(3),
        });
    }
    return result;
}

QStringList SqliteUserStore::playlistIds()
{
    QStringList ids;
    Statement rows = m_db.prepare(QStringLiteral(
        "SELECT p.id FROM playlists p JOIN entities e ON e.id = p.id WHERE e.deleted_at IS NULL ORDER BY p.sort_order, p.id"));
    while (rows.step())
        ids.append(rows.text(0));
    return ids;
}

QString SqliteUserStore::createPlaylist(const QString &name, const QStringList &trackIds)
{
    Transaction transaction(m_db);
    const QString id = EntityId::create().toString();
    const qint64 time = now();
    m_db.prepare(QStringLiteral("INSERT INTO entities(id, kind, created_at, updated_at) VALUES (?, 'playlist', ?, ?)"))
        .bind(1, id).bind(2, time).bind(3, time).step();
    m_db.prepare(QStringLiteral("INSERT INTO playlists(id, name, sort_order) "
                                "SELECT ?, ?, ifnull(max(sort_order), -1) + 1 FROM playlists"))
        .bind(1, id).bind(2, name).step();
    recordChange(QStringLiteral("playlists"), id);
    appendEntries(id, trackIds);
    transaction.commit();
    return id;
}

void SqliteUserStore::touchPlaylist(const QString &playlistId)
{
    m_db.prepare(QStringLiteral("UPDATE entities SET updated_at = ?, revision = revision + 1 WHERE id = ?"))
        .bind(1, now()).bind(2, playlistId).step();
    recordChange(QStringLiteral("playlists"), playlistId);
}

void SqliteUserStore::renamePlaylist(const QString &playlistId, const QString &name)
{
    Transaction transaction(m_db);
    m_db.prepare(QStringLiteral("UPDATE playlists SET name = ? WHERE id = ?")).bind(1, name).bind(2, playlistId).step();
    touchPlaylist(playlistId);
    transaction.commit();
}

void SqliteUserStore::deletePlaylist(const QString &playlistId)
{
    Transaction transaction(m_db);
    m_db.prepare(QStringLiteral("DELETE FROM entities WHERE id = ? AND kind = 'playlist'")).bind(1, playlistId).step();
    recordChange(QStringLiteral("playlists"), playlistId, true);
    transaction.commit();
}

void SqliteUserStore::movePlaylist(const QString &playlistId, int toIndex)
{
    Transaction transaction(m_db);
    QStringList ids = playlistIds();
    const qsizetype from = ids.indexOf(playlistId);
    if (from < 0 || toIndex < 0 || toIndex >= ids.size())
        return;
    ids.move(from, toIndex);
    Statement update = m_db.prepare(QStringLiteral("UPDATE playlists SET sort_order = ?1 WHERE id = ?2"));
    for (qint64 i = 0; i < ids.size(); ++i) {
        update.bind(1, i).bind(2, ids.at(i)).step();
        update.reset();
    }
    touchPlaylist(playlistId);
    transaction.commit();
}

QList<PlaylistEntry> SqliteUserStore::playlistEntries(const QString &playlistId)
{
    QList<PlaylistEntry> result;
    Statement rows = m_db.prepare(selectTracksAnd(QStringLiteral("x.id")) + QStringLiteral(
        "JOIN playlist_entries x ON x.entity_id = t.id "
        "WHERE x.playlist_id = ? AND x.deleted_at IS NULL ORDER BY x.rank, x.id"));
    rows.bind(1, playlistId);
    while (rows.step())
        result.append({.id = rows.text(kTrackColumns), .track = readTrack(rows)});
    return result;
}

void SqliteUserStore::appendEntries(const QString &playlistId, const QStringList &trackIds)
{
    Statement last = m_db.prepare(QStringLiteral("SELECT max(rank) FROM playlist_entries WHERE playlist_id = ?"));
    last.bind(1, playlistId).step();
    QString rank = last.text(0);
    last.reset();
    Statement insert = m_db.prepare(QStringLiteral(
        "INSERT INTO playlist_entries(id, playlist_id, entity_id, rank, created_at, updated_at) "
        "SELECT ?1, ?2, id, ?4, ?5, ?5 FROM entities WHERE id = ?3"));
    for (const QString &trackId : trackIds) {
        const QString id = EntityId::create().toString();
        rank = rankBetween(rank, {});
        insert.bind(1, id).bind(2, playlistId).bind(3, trackId).bind(4, rank).bind(5, now()).step();
        insert.reset();
        recordChange(QStringLiteral("playlist_entries"), id);
    }
}

void SqliteUserStore::addToPlaylist(const QString &playlistId, const QStringList &trackIds)
{
    Transaction transaction(m_db);
    appendEntries(playlistId, trackIds);
    transaction.commit();
}

void SqliteUserStore::removeFromPlaylist(const QString &entryId)
{
    Transaction transaction(m_db);
    m_db.prepare(QStringLiteral("DELETE FROM playlist_entries WHERE id = ?")).bind(1, entryId).step();
    recordChange(QStringLiteral("playlist_entries"), entryId, true);
    transaction.commit();
}

void SqliteUserStore::movePlaylistEntry(const QString &entryId, const QString &beforeEntryId)
{
    if (entryId == beforeEntryId)
        return;
    Transaction transaction(m_db);
    Statement playlist = m_db.prepare(QStringLiteral("SELECT playlist_id FROM playlist_entries WHERE id = ?"));
    if (!playlist.bind(1, entryId).step())
        return;
    const QString playlistId = playlist.text(0);
    playlist.reset();

    QString after;
    if (!beforeEntryId.isEmpty()) {
        Statement next = m_db.prepare(QStringLiteral("SELECT rank FROM playlist_entries WHERE id = ? AND playlist_id = ?"));
        if (!next.bind(1, beforeEntryId).bind(2, playlistId).step())
            return;
        after = next.text(0);
    }
    Statement previous = m_db.prepare(QStringLiteral(
        "SELECT max(rank) FROM playlist_entries WHERE playlist_id = ?1 AND id <> ?2 AND (?3 IS NULL OR rank < ?3)"));
    previous.bind(1, playlistId).bind(2, entryId);
    bindText(previous, 3, after);
    previous.step();
    const QString rank = rankBetween(previous.text(0), after);
    previous.reset();

    m_db.prepare(QStringLiteral("UPDATE playlist_entries SET rank = ?, updated_at = ?, revision = revision + 1 WHERE id = ?"))
        .bind(1, rank).bind(2, now()).bind(3, entryId).step();
    recordChange(QStringLiteral("playlist_entries"), entryId);
    transaction.commit();
}

QList<TrackItem> SqliteUserStore::favorites()
{
    QList<TrackItem> result;
    Statement rows = m_db.prepare(selectTracks() + QStringLiteral(
        "JOIN favorites v ON v.entity_id = t.id WHERE v.deleted_at IS NULL ORDER BY v.created_at DESC, t.sort_title"));
    while (rows.step())
        result.append(readTrack(rows));
    return result;
}

void SqliteUserStore::setFavorite(const QString &trackId, bool favorite)
{
    Transaction transaction(m_db);
    if (favorite) {
        m_db.prepare(QStringLiteral("INSERT OR IGNORE INTO favorites(entity_id, created_at, updated_at) "
                                    "SELECT id, ?2, ?2 FROM entities WHERE id = ?1"))
            .bind(1, trackId).bind(2, now()).step();
    } else {
        m_db.prepare(QStringLiteral("DELETE FROM favorites WHERE entity_id = ?")).bind(1, trackId).step();
    }
    recordChange(QStringLiteral("favorites"), trackId, !favorite);
    transaction.commit();
}

QList<HistoryItem> SqliteUserStore::history(const std::optional<MediaKind> &kind, int limit)
{
    QList<HistoryItem> result;
    Statement rows = m_db.prepare(QStringLiteral(
        "SELECT h.id, h.entity_id, h.path, h.title_snapshot, h.subtitle_snapshot, a.cache_key, h.media_kind, "
        "  h.started_at, h.played_ms, h.end_position_ms, h.duration_ms, h.completed, %1 "
        "FROM playback_history h "
        "LEFT JOIN entity_artwork ea ON ea.entity_id = h.entity_id AND ea.role = 'cover' "
        "LEFT JOIN artwork a ON a.id = ea.artwork_id "
        "WHERE h.deleted_at IS NULL AND (?1 IS NULL OR h.media_kind = ?1) ORDER BY h.started_at DESC, h.id DESC LIMIT ?2").arg(selectNames(QStringLiteral("h.entity_id"))));
    bindText(rows, 1, kind ? kindName(*kind) : QString());
    rows.bind(2, qint64(limit));
    while (rows.step()) {
        result.append({
            .id = rows.text(0),
            .trackId = rows.text(1),
            .path = rows.text(2),
            .title = rows.text(3),
            .subtitle = rows.text(4),
            .artworkKey = rows.text(5),
            .kind = rows.text(6) == u"video" ? MediaKind::Video : MediaKind::Music,
            .startedAtMs = rows.integer(7),
            .playedMs = rows.integer(8),
            .endPositionMs = rows.integer(9),
            .durationMs = rows.integer(10),
            .completed = rows.integer(11) != 0,
            .artists = readNames(rows.text(12)),
        });
    }
    return result;
}

void SqliteUserStore::saveHistory(const HistoryItem &item)
{
    Transaction transaction(m_db);
    Statement save = m_db.prepare(QStringLiteral(
        "INSERT INTO playback_history(id, entity_id, path, title_snapshot, subtitle_snapshot, media_kind, started_at, "
        "  ended_at, played_ms, end_position_ms, duration_ms, completed, created_at, updated_at) "
        "VALUES (?1, (SELECT id FROM entities WHERE id = ?2), ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?8, ?8) "
        "ON CONFLICT(id) DO UPDATE SET media_kind = ?6, ended_at = ?8, played_ms = ?9, end_position_ms = ?10, "
        "  duration_ms = ?11, completed = ?12, updated_at = ?8, revision = revision + 1"));
    save.bind(1, item.id);
    bindText(save, 2, item.trackId);
    bindText(save, 3, item.path);
    save.bind(4, item.title);
    bindText(save, 5, item.subtitle);
    save.bind(6, kindName(item.kind)).bind(7, item.startedAtMs).bind(8, now()).bind(9, item.playedMs)
        .bind(10, item.endPositionMs).bind(11, item.durationMs).bind(12, qint64(item.completed)).step();
    recordChange(QStringLiteral("playback_history"), item.id);
    transaction.commit();
}

void SqliteUserStore::removeHistory(const QString &historyId)
{
    Transaction transaction(m_db);
    m_db.prepare(QStringLiteral("DELETE FROM playback_history WHERE id = ?")).bind(1, historyId).step();
    recordChange(QStringLiteral("playback_history"), historyId, true);
    transaction.commit();
}

void SqliteUserStore::clearHistory()
{
    Transaction transaction(m_db);
    QStringList ids;
    {
        Statement rows = m_db.prepare(QStringLiteral("SELECT id FROM playback_history"));
        while (rows.step())
            ids.append(rows.text(0));
    }
    m_db.execute(QStringLiteral("DELETE FROM playback_history"));
    for (const QString &id : ids)
        recordChange(QStringLiteral("playback_history"), id, true);
    transaction.commit();
}

ListeningStats SqliteUserStore::listeningStats(qint64 sinceMs, int limit)
{
    ListeningStats stats;
    Statement plays = m_db.prepare(QStringLiteral(
        "SELECT started_at, played_ms, media_kind, ifnull(path, '') LIKE 'https://%' FROM playback_history "
        "WHERE deleted_at IS NULL AND started_at >= ? ORDER BY started_at"));
    plays.bind(1, sinceMs);
    while (plays.step()) {
        stats.plays.append({.startedAtMs = plays.integer(0), .playedMs = plays.integer(1),
                            .source = plays.integer(3)            ? PlaySource::YouTube
                                      : plays.text(2) == u"video" ? PlaySource::Video
                                                                  : PlaySource::Music});
    }

    // Skipping through songs does not make them favorites.
    const QString counted = QStringLiteral("sum(h.completed OR h.played_ms >= 30000)");
    const QString time = QStringLiteral("sum(h.played_ms)");
    const QString period = QStringLiteral("h.deleted_at IS NULL AND h.started_at >= ?1 ");
    const QString cover = QStringLiteral(
        "LEFT JOIN entity_artwork ea ON ea.entity_id = h.entity_id AND ea.role = 'cover' "
        "LEFT JOIN artwork a ON a.id = ea.artwork_id ");
    const auto read = [&](const QString &sql) {
        QList<RankedItem> items;
        Statement rows = m_db.prepare(sql + QStringLiteral(" LIMIT ?2"));
        rows.bind(1, sinceMs).bind(2, qint64(limit));
        while (rows.step()) {
            items.append({.trackId = rows.text(0), .title = rows.text(1), .subtitle = rows.text(2),
                          .artworkKey = rows.text(3), .plays = int(rows.integer(4)), .playedMs = rows.integer(5)});
        }
        return items;
    };
    stats.tracks = read(QStringLiteral(
        "SELECT t.id, coalesce(t.title, h.title_snapshot), coalesce(t.artist_text, h.subtitle_snapshot), min(a.cache_key), "
        "  %1 AS plays, %2 AS time FROM playback_history h LEFT JOIN tracks t ON t.id = h.entity_id %3"
        "WHERE %4 AND h.media_kind = 'music' "
        "GROUP BY coalesce(h.entity_id, h.path, h.title_snapshot || char(10) || ifnull(h.subtitle_snapshot, '')) "
        "HAVING plays > 0 ORDER BY plays DESC, time DESC, 2").arg(counted, time, cover, period));
    stats.artists = read(QStringLiteral(
        "SELECT NULL, ar.name, NULL, NULL, %1 AS plays, %2 AS time FROM playback_history h "
        "JOIN track_artists x ON x.track_id = h.entity_id JOIN artists ar ON ar.id = x.artist_id "
        "WHERE %3 AND h.media_kind = 'music' GROUP BY ar.id HAVING plays > 0 ORDER BY plays DESC, time DESC, 2")
        .arg(counted, time, period));
    stats.albums = read(QStringLiteral(
        "SELECT NULL, al.title, ar.name, min(a.cache_key), %1 AS plays, %2 AS time FROM playback_history h "
        "JOIN tracks t ON t.id = h.entity_id JOIN albums al ON al.id = t.album_id "
        "LEFT JOIN artists ar ON ar.id = al.album_artist_id %3"
        "WHERE %4 AND h.media_kind = 'music' GROUP BY al.id HAVING plays > 0 ORDER BY plays DESC, time DESC, 2")
        .arg(counted, time, cover, period));
    stats.videos = read(QStringLiteral(
        "SELECT NULL, h.title_snapshot, iif(h.path LIKE 'https://%', 'YouTube', NULL), min(a.cache_key), "
        "  %1 AS plays, %2 AS time FROM playback_history h %3"
        "WHERE %4 AND h.media_kind = 'video' GROUP BY coalesce(h.entity_id, h.path, h.title_snapshot) "
        "HAVING plays > 0 ORDER BY time DESC, plays DESC, 2").arg(counted, time, cover, period));
    return stats;
}

QString SqliteUserStore::videoId(const QString &path)
{
    Statement row = m_db.prepare(QStringLiteral(
        "SELECT v.id FROM media_files f JOIN videos v ON v.id = f.entity_id WHERE f.path_key = ?"));
    return row.bind(1, pathKey(path)).step() ? row.text(0) : QString();
}

VideoProgress SqliteUserStore::videoProgress(const QString &path)
{
    if (const QString id = videoId(path); !id.isEmpty()) {
        Statement row = m_db.prepare(QStringLiteral(
            "SELECT position_ms, completed_at IS NOT NULL FROM playback_positions WHERE entity_id = ?"));
        if (row.bind(1, id).step())
            return {.positionMs = row.integer(0), .watched = row.integer(1) != 0};
        return {};
    }
    Statement row = m_db.prepare(QStringLiteral(
        "SELECT end_position_ms, completed FROM playback_history "
        "WHERE path = ? AND media_kind = 'video' AND deleted_at IS NULL ORDER BY started_at DESC LIMIT 1"));
    if (!row.bind(1, path).step())
        return {};
    const bool finished = row.integer(1) != 0;
    return {.positionMs = finished ? 0 : row.integer(0), .watched = finished};
}

void SqliteUserStore::saveVideoPosition(const QString &path, qint64 positionMs, bool finished)
{
    if (const QString id = videoId(path); !id.isEmpty())
        savePosition(id, finished ? 0 : positionMs, finished || videoProgress(path).watched);
}

void SqliteUserStore::setWatched(const QString &videoId, bool watched)
{
    savePosition(videoId, 0, watched);
}

void SqliteUserStore::savePosition(const QString &videoId, qint64 positionMs, bool watched)
{
    Transaction transaction(m_db);
    m_db.prepare(QStringLiteral(
        "INSERT INTO playback_positions(entity_id, position_ms, completed_at, created_at, updated_at) "
        "VALUES (?1, ?2, iif(?3, ?4, NULL), ?4, ?4) "
        "ON CONFLICT(entity_id) DO UPDATE SET position_ms = ?2, "
        "  completed_at = iif(?3, ifnull(completed_at, ?4), NULL), updated_at = ?4, revision = revision + 1"))
        .bind(1, videoId).bind(2, positionMs).bind(3, qint64(watched)).bind(4, now()).step();
    recordChange(QStringLiteral("playback_positions"), videoId);
    transaction.commit();
}

QList<TrackItem> SqliteUserStore::recentlyPlayed(int limit)
{
    QList<TrackItem> result;
    Statement rows = m_db.prepare(selectTracks() + QStringLiteral(
        "JOIN (SELECT entity_id, max(started_at) AS played_at FROM playback_history "
        "  WHERE deleted_at IS NULL AND entity_id IS NOT NULL GROUP BY entity_id) h ON h.entity_id = t.id "
        "ORDER BY h.played_at DESC LIMIT ?"));
    rows.bind(1, qint64(limit));
    while (rows.step())
        result.append(readTrack(rows));
    return result;
}

QList<GroupItem> SqliteUserStore::recentlyAddedAlbums(int limit)
{
    QList<GroupItem> result;
    Statement rows = m_db.prepare(QStringLiteral(
        "SELECT al.id, al.title, coalesce(ar.name, min(t.artist_text)), "
        "  ar.id IS NULL AND (al.is_compilation OR min(t.artist_text) <> max(t.artist_text)), "
        "  max(t.year), count(*), sum(t.duration_ms), "
        "  (SELECT a.cache_key FROM tracks s JOIN entity_artwork ea ON ea.entity_id = s.id "
        "   JOIN artwork a ON a.id = ea.artwork_id WHERE s.album_id = al.id "
        "   ORDER BY s.disc_number, s.track_number LIMIT 1) "
        "FROM albums al JOIN entities e ON e.id = al.id JOIN tracks t ON t.album_id = al.id "
        "LEFT JOIN artists ar ON ar.id = al.album_artist_id "
        "WHERE EXISTS (SELECT 1 FROM media_files f WHERE f.entity_id = t.id AND f.missing_since IS NULL) "
        "GROUP BY al.id ORDER BY e.created_at DESC, al.id DESC LIMIT ?"));
    rows.bind(1, qint64(limit));
    while (rows.step()) {
        const bool variousArtists = rows.integer(3) != 0;
        result.append({
            .id = rows.text(0),
            .title = rows.text(1),
            .subtitle = variousArtists ? QString() : rows.text(2),
            .variousArtists = variousArtists,
            .artworkKey = rows.text(7),
            .year = static_cast<int>(rows.integer(4)),
            .trackCount = static_cast<int>(rows.integer(5)),
            .durationMs = rows.integer(6),
        });
    }
    return result;
}

} // namespace tempest
