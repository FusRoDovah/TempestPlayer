#include "SqliteLibraryStore.h"

#include "Models/EntityId.h"
#include "TrackQuery.h"

#include <QDateTime>
#include <QDir>
#include <QHash>
#include <QRegularExpression>

namespace tempest {
namespace {

constexpr int kHashVersion = 1;

qint64 now()
{
    return QDateTime::currentMSecsSinceEpoch();
}

/// Makes spellings equal that a person would call equal: case, full-width
/// characters and extra spaces.
QString searchText(const QString &text)
{
    return text.normalized(QString::NormalizationForm_KC).toCaseFolded().simplified();
}

QString sortText(const QString &text)
{
    const QString key = searchText(text);
    return key.startsWith(QLatin1String("the ")) ? key.sliced(4) : key;
}

/// The folder an album lives in, ignoring "CD 1" style subfolders.
QString albumFolderKey(const QString &path)
{
    static const QRegularExpression discFolder(QStringLiteral("/(cd|disc|disk)[ _-]*\\d+$"));
    QString folder = pathKey(path).section(u'/', 0, -2);
    return folder.remove(discFolder);
}

const auto kKnownFileColumns = QStringLiteral("SELECT f.id, f.entity_id, f.path, f.size_bytes, f.mtime_ms, "
                                              "f.missing_since, e.kind = 'video' FROM media_files f "
                                              "JOIN entities e ON e.id = f.entity_id ");

QList<KnownFile> readKnownFiles(Statement &rows)
{
    QList<KnownFile> files;
    while (rows.step()) {
        files.append({
            .id = rows.text(0),
            .entityId = rows.text(1),
            .stamp = {.path = rows.text(2), .sizeBytes = rows.integer(3), .modifiedMs = rows.integer(4)},
            .missing = !rows.isNull(5),
            .isVideo = rows.integer(6) != 0,
        });
    }
    return files;
}

/// Binds a value, or NULL for "not stated".
void bindKnown(Statement &statement, int index, qint64 value)
{
    if (value > 0)
        statement.bind(index, value);
    else
        statement.bindNull(index);
}

void bindKnown(Statement &statement, int index, const std::optional<double> &value)
{
    if (value)
        statement.bind(index, *value);
    else
        statement.bindNull(index);
}

void bindKnown(Statement &statement, int index, const QString &value)
{
    if (!value.isEmpty())
        statement.bind(index, value);
    else
        statement.bindNull(index);
}

QString escapeLike(QString text)
{
    return text.replace(u'\\', QLatin1String("\\\\"))
        .replace(u'%', QLatin1String("\\%"))
        .replace(u'_', QLatin1String("\\_"));
}

/// A condition on tracks `t`, with the values for its parameters.
struct Condition {
    QString sql;
    QStringList values;
};

/// Selects the tracks that have a file and match the filter.
Condition matching(const LibraryFilter &filter)
{
    Condition condition;
    condition.sql = QStringLiteral("EXISTS (SELECT 1 FROM media_files f WHERE f.entity_id = t.id "
                                   "AND f.missing_since IS NULL");
    if (!filter.codec.isEmpty()) {
        condition.sql += QStringLiteral(" AND f.audio_codec = ?");
        condition.values.append(filter.codec);
    }
    condition.sql += u')';
    if (!filter.artistId.isEmpty()) {
        condition.sql += QStringLiteral(" AND t.id IN (SELECT track_id FROM track_artists WHERE artist_id = ?)");
        condition.values.append(filter.artistId);
    }

    // The index finds any run of three or more characters. Shorter words,
    // common in Japanese, have to be compared with every row.
    QStringList phrases;
    QStringList conditions;
    QStringList values;
    const QStringList words = searchText(filter.text).split(u' ', Qt::SkipEmptyParts);
    for (QString word : words) {
        if (word.toUcs4().size() >= 3) {
            phrases.append(u'"' + word.replace(u'"', QLatin1String("\"\"")) + u'"');
        } else {
            conditions.append(QStringLiteral("(title || char(10) || people || char(10) || collection) LIKE ? ESCAPE '\\'"));
            values.append(u'%' + escapeLike(word) + u'%');
        }
    }
    if (!phrases.isEmpty()) {
        conditions.prepend(QStringLiteral("search_index MATCH ?"));
        values.prepend(phrases.join(QLatin1String(" AND ")));
    }
    if (!conditions.isEmpty()) {
        condition.sql += QStringLiteral(" AND t.id IN (SELECT entity_id FROM search_index WHERE ")
            + conditions.join(QLatin1String(" AND ")) + u')';
        condition.values.append(values);
    }
    return condition;
}

void bindAll(Statement &statement, const QStringList &values)
{
    int index = 1;
    for (const QString &value : values)
        statement.bind(index++, value);
}

} // namespace

void SqliteLibraryStore::transaction(const std::function<void()> &changes)
{
    Transaction transaction(m_db);
    changes();
    transaction.commit();
}

QList<LibraryFolder> SqliteLibraryStore::folders()
{
    QList<LibraryFolder> result;
    Statement rows = m_db.prepare(QStringLiteral("SELECT id, path FROM library_folders ORDER BY path_key"));
    while (rows.step())
        result.append({rows.text(0), rows.text(1)});
    return result;
}

LibraryFolder SqliteLibraryStore::addFolder(const QString &path)
{
    const QString key = pathKey(path);
    const QList<LibraryFolder> known = folders();
    for (const LibraryFolder &folder : known) {
        if ((key + u'/').startsWith(pathKey(folder.path) + u'/'))
            return folder; // Already covered.
    }

    const LibraryFolder added{EntityId::create().toString(), QDir::cleanPath(QDir::fromNativeSeparators(path))};
    m_db.prepare(QStringLiteral("INSERT INTO library_folders(id, path, path_key) VALUES (?, ?, ?)"))
        .bind(1, added.id).bind(2, added.path).bind(3, key).step();
    m_db.prepare(QStringLiteral("UPDATE media_files SET folder_id = ?1 "
                                "WHERE path_key >= ?2 || '/' AND path_key < ?2 || '0'"))
        .bind(1, added.id).bind(2, key).step();
    for (const LibraryFolder &folder : known) {
        if (pathKey(folder.path).startsWith(key + u'/'))
            m_db.prepare(QStringLiteral("DELETE FROM library_folders WHERE id = ?")).bind(1, folder.id).step();
    }
    return added;
}

void SqliteLibraryStore::removeFolder(const QString &folderId)
{
    m_db.prepare(QStringLiteral("UPDATE media_files SET missing_since = ? "
                                "WHERE folder_id = ? AND missing_since IS NULL"))
        .bind(1, now()).bind(2, folderId).step();
    m_db.prepare(QStringLiteral("DELETE FROM library_folders WHERE id = ?")).bind(1, folderId).step();
}

QList<KnownFile> SqliteLibraryStore::filesBelow(const QString &folderPath)
{
    // '0' is the character after '/', so this covers everything below the folder.
    Statement rows = m_db.prepare(kKnownFileColumns
        + QStringLiteral("WHERE f.path_key >= ?1 || '/' AND f.path_key < ?1 || '0'"));
    rows.bind(1, pathKey(folderPath));
    return readKnownFiles(rows);
}

QList<KnownFile> SqliteLibraryStore::filesWithContent(qint64 sizeBytes, const QByteArray &hash)
{
    Statement rows = m_db.prepare(kKnownFileColumns
        + QStringLiteral("WHERE f.size_bytes = ? AND f.content_hash = ? AND f.hash_version = ?"));
    rows.bind(1, sizeBytes).bind(2, QString::fromLatin1(hash)).bind(3, qint64(kHashVersion));
    return readKnownFiles(rows);
}

QList<KnownFile> SqliteLibraryStore::missingFilesLike(const TrackMetadata &metadata)
{
    Statement rows = m_db.prepare(kKnownFileColumns + QStringLiteral(
        "JOIN tracks t ON t.id = f.entity_id LEFT JOIN albums al ON al.id = t.album_id "
        "WHERE f.missing_since IS NOT NULL AND t.title = ? AND t.artist_text = ? "
        "AND ifnull(al.title, '') = ? AND abs(ifnull(t.duration_ms, 0) - ?) <= 500"));
    rows.bind(1, metadata.title).bind(2, metadata.artists.join(QLatin1String(", ")))
        .bind(3, metadata.album).bind(4, metadata.durationMs);
    return readKnownFiles(rows);
}

QString SqliteLibraryStore::createEntity(const QString &kind)
{
    const QString id = EntityId::create().toString();
    const qint64 time = now();
    m_db.prepare(QStringLiteral("INSERT INTO entities(id, kind, created_at, updated_at) VALUES (?, ?, ?, ?)"))
        .bind(1, id).bind(2, kind).bind(3, time).bind(4, time).step();
    return id;
}

QString SqliteLibraryStore::entityFor(const std::optional<KnownFile> &existing, const QString &kind)
{
    if (!existing)
        return createEntity(kind);
    m_db.prepare(QStringLiteral("UPDATE entities SET updated_at = ?, revision = revision + 1 WHERE id = ?"))
        .bind(1, now()).bind(2, existing->entityId).step();
    return existing->entityId;
}

QString SqliteLibraryStore::artistId(const QString &name)
{
    const QString key = searchText(name);
    Statement found = m_db.prepare(QStringLiteral("SELECT id FROM artists WHERE match_key = ?"));
    if (found.bind(1, key).step())
        return found.text(0);
    const QString id = createEntity(QStringLiteral("artist"));
    m_db.prepare(QStringLiteral("INSERT INTO artists(id, name, sort_name, match_key) VALUES (?, ?, ?, ?)"))
        .bind(1, id).bind(2, name).bind(3, sortText(name)).bind(4, key).step();
    return id;
}

QString SqliteLibraryStore::genreId(const QString &name)
{
    const QString key = searchText(name);
    Statement found = m_db.prepare(QStringLiteral("SELECT id FROM genres WHERE match_key = ?"));
    if (found.bind(1, key).step())
        return found.text(0);
    const QString id = createEntity(QStringLiteral("genre"));
    m_db.prepare(QStringLiteral("INSERT INTO genres(id, name, match_key) VALUES (?, ?, ?)"))
        .bind(1, id).bind(2, name).bind(3, key).step();
    return id;
}

QString SqliteLibraryStore::albumId(const TrackMetadata &metadata, const QString &path)
{
    if (metadata.album.isEmpty())
        return {};

    // Without an album artist, tracks by different people still belong to one
    // album if they lie in the same folder.
    QString key = searchText(metadata.album);
    const QString albumArtist = metadata.albumArtist.isEmpty() ? QString() : artistId(metadata.albumArtist);
    if (albumArtist.isEmpty())
        key += u'\n' + albumFolderKey(path);

    Statement found = m_db.prepare(QStringLiteral(
        "SELECT id FROM albums WHERE match_key = ? AND album_artist_id IS ?"));
    found.bind(1, key);
    bindKnown(found, 2, albumArtist);
    QString id;
    if (found.step()) {
        id = found.text(0);
    } else {
        id = createEntity(QStringLiteral("album"));
        Statement insert = m_db.prepare(QStringLiteral(
            "INSERT INTO albums(id, title, sort_title, match_key, album_artist_id) VALUES (?, ?, ?, ?, ?)"));
        insert.bind(1, id).bind(2, metadata.album).bind(3, sortText(metadata.album)).bind(4, key);
        bindKnown(insert, 5, albumArtist);
        insert.step();
    }
    if (metadata.isCompilation)
        m_db.prepare(QStringLiteral("UPDATE albums SET is_compilation = 1 WHERE id = ?")).bind(1, id).step();
    return id;
}

QString SqliteLibraryStore::folderIdFor(const QString &path)
{
    const QString key = pathKey(path);
    for (const LibraryFolder &folder : folders()) {
        if (key.startsWith(pathKey(folder.path) + u'/'))
            return folder.id;
    }
    return {};
}

void SqliteLibraryStore::saveFile(const QString &fileId, const QString &entityId, const FileStamp &stamp,
                                  const QByteArray &hash, const TrackMetadata &metadata)
{
    // Another file may have been known at this path. Its content is gone from
    // here, but it can still turn up elsewhere.
    const QString key = pathKey(stamp.path);
    m_db.prepare(QStringLiteral("UPDATE media_files SET path_key = 'replaced:' || id, "
                                "missing_since = ifnull(missing_since, ?) WHERE path_key = ? AND id <> ?"))
        .bind(1, now()).bind(2, key).bind(3, fileId).step();

    Statement save = m_db.prepare(QStringLiteral(
        "INSERT INTO media_files(id, entity_id, folder_id, path, path_key, size_bytes, mtime_ms, content_hash, "
        "hash_version, audio_codec, sample_rate, bit_depth, channels, bitrate, first_seen_at, last_seen_at) "
        "VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14, ?15, ?15) "
        "ON CONFLICT(id) DO UPDATE SET entity_id = ?2, folder_id = ?3, path = ?4, path_key = ?5, size_bytes = ?6, "
        "mtime_ms = ?7, content_hash = ?8, hash_version = ?9, audio_codec = ?10, sample_rate = ?11, bit_depth = ?12, "
        "channels = ?13, bitrate = ?14, last_seen_at = ?15, missing_since = NULL"));
    save.bind(1, fileId).bind(2, entityId);
    bindKnown(save, 3, folderIdFor(stamp.path));
    save.bind(4, stamp.path).bind(5, key).bind(6, stamp.sizeBytes).bind(7, stamp.modifiedMs)
        .bind(8, QString::fromLatin1(hash)).bind(9, qint64(kHashVersion)).bind(10, metadata.codec);
    bindKnown(save, 11, qint64(metadata.sampleRate));
    bindKnown(save, 12, qint64(metadata.bitDepth));
    bindKnown(save, 13, qint64(metadata.channels));
    bindKnown(save, 14, qint64(metadata.bitrate));
    save.bind(15, now()).step();
}

void SqliteLibraryStore::saveArtwork(const QString &entityId, const QString &artworkKey)
{
    if (artworkKey.isEmpty()) {
        m_db.prepare(QStringLiteral("DELETE FROM entity_artwork WHERE entity_id = ?")).bind(1, entityId).step();
        return;
    }
    m_db.prepare(QStringLiteral(
        "INSERT OR IGNORE INTO artwork(id, content_hash, cache_key, mime_type, source, created_at) "
        "VALUES (?1, ?2, ?2, 'image/jpeg', 'file', ?3)"))
        .bind(1, EntityId::create().toString()).bind(2, artworkKey).bind(3, now()).step();
    m_db.prepare(QStringLiteral("INSERT OR REPLACE INTO entity_artwork(entity_id, artwork_id) "
                                "SELECT ?, id FROM artwork WHERE content_hash = ?"))
        .bind(1, entityId).bind(2, artworkKey).step();
}

void SqliteLibraryStore::updateSearch(const QString &entityId, const TrackMetadata &metadata)
{
    m_db.prepare(QStringLiteral("DELETE FROM search_index WHERE rowid = (SELECT row FROM entities WHERE id = ?)"))
        .bind(1, entityId).step();
    const QStringList people = metadata.artists + QStringList(metadata.albumArtist);
    const QStringList collection = QStringList(metadata.album) + metadata.genres;
    m_db.prepare(QStringLiteral("INSERT INTO search_index(rowid, entity_id, kind, title, people, collection) "
                                "SELECT row, id, kind, ?, ?, ? FROM entities WHERE id = ?"))
        .bind(1, searchText(metadata.title)).bind(2, searchText(people.join(u' ')))
        .bind(3, searchText(collection.join(u' '))).bind(4, entityId).step();
}

void SqliteLibraryStore::saveTrack(const FileStamp &stamp, const QByteArray &hash, const TrackMetadata &metadata,
                                   const QString &artworkKey, const std::optional<KnownFile> &existing)
{
    const QString id = entityFor(existing, QStringLiteral("track"));
    const QString album = albumId(metadata, stamp.path);
    Statement save = m_db.prepare(QStringLiteral(
        "INSERT INTO tracks(id, title, sort_title, artist_text, album_id, disc_number, track_number, year, "
        "duration_ms, rg_track_gain, rg_track_peak, rg_album_gain, rg_album_peak) "
        "VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13) "
        "ON CONFLICT(id) DO UPDATE SET title = ?2, sort_title = ?3, artist_text = ?4, album_id = ?5, "
        "disc_number = ?6, track_number = ?7, year = ?8, duration_ms = ?9, rg_track_gain = ?10, "
        "rg_track_peak = ?11, rg_album_gain = ?12, rg_album_peak = ?13"));
    save.bind(1, id).bind(2, metadata.title).bind(3, sortText(metadata.title))
        .bind(4, metadata.artists.join(QLatin1String(", ")));
    bindKnown(save, 5, album);
    bindKnown(save, 6, qint64(metadata.discNumber));
    bindKnown(save, 7, qint64(metadata.trackNumber));
    bindKnown(save, 8, qint64(metadata.year));
    bindKnown(save, 9, metadata.durationMs);
    bindKnown(save, 10, metadata.trackGain);
    bindKnown(save, 11, metadata.trackPeak);
    bindKnown(save, 12, metadata.albumGain);
    bindKnown(save, 13, metadata.albumPeak);
    save.step();

    m_db.prepare(QStringLiteral("DELETE FROM track_artists WHERE track_id = ?")).bind(1, id).step();
    qint64 position = 0;
    for (const QString &artist : metadata.artists) {
        m_db.prepare(QStringLiteral("INSERT INTO track_artists(track_id, artist_id, position) VALUES (?, ?, ?)"))
            .bind(1, id).bind(2, artistId(artist)).bind(3, position++).step();
    }
    m_db.prepare(QStringLiteral("DELETE FROM track_genres WHERE track_id = ?")).bind(1, id).step();
    for (const QString &genre : metadata.genres) {
        m_db.prepare(QStringLiteral("INSERT OR IGNORE INTO track_genres(track_id, genre_id) VALUES (?, ?)"))
            .bind(1, id).bind(2, genreId(genre)).step();
    }

    saveFile(existing ? existing->id : EntityId::create().toString(), id, stamp, hash, metadata);
    saveArtwork(id, artworkKey);
    updateSearch(id, metadata);
}

void SqliteLibraryStore::saveVideo(const FileStamp &stamp, const QByteArray &hash, const QString &title,
                                   const VideoMetadata &metadata, const QString &artworkKey,
                                   const std::optional<KnownFile> &existing)
{
    const QString id = entityFor(existing, QStringLiteral("video"));
    Statement save = m_db.prepare(QStringLiteral(
        "INSERT INTO videos(id, title, sort_title, duration_ms) VALUES (?1, ?2, ?3, ?4) "
        "ON CONFLICT(id) DO UPDATE SET title = ?2, sort_title = ?3, duration_ms = ?4"));
    save.bind(1, id).bind(2, title).bind(3, sortText(title));
    bindKnown(save, 4, metadata.durationMs);
    save.step();

    const QString fileId = existing ? existing->id : EntityId::create().toString();
    saveFile(fileId, id, stamp, hash, {});
    Statement details = m_db.prepare(QStringLiteral(
        "UPDATE media_files SET audio_codec = NULL, video_codec = ?, width = ?, height = ? WHERE id = ?"));
    bindKnown(details, 1, metadata.codec);
    bindKnown(details, 2, qint64(metadata.width));
    bindKnown(details, 3, qint64(metadata.height));
    details.bind(4, fileId).step();
    saveArtwork(id, artworkKey);
}

QList<VideoItem> SqliteLibraryStore::videos()
{
    QList<VideoItem> result;
    Statement rows = m_db.prepare(QStringLiteral(
        "SELECT v.id, v.title, f.path, f.video_codec, a.cache_key, f.width, f.height, v.duration_ms, "
        "  p.position_ms, p.updated_at, p.completed_at IS NOT NULL "
        "FROM videos v "
        "JOIN media_files f ON f.id = (SELECT c.id FROM media_files c WHERE c.entity_id = v.id "
        "  AND c.missing_since IS NULL ORDER BY c.path_key LIMIT 1) "
        "LEFT JOIN playback_positions p ON p.entity_id = v.id "
        "LEFT JOIN entity_artwork ea ON ea.entity_id = v.id AND ea.role = 'cover' "
        "LEFT JOIN artwork a ON a.id = ea.artwork_id"));
    while (rows.step()) {
        result.append({
            .id = rows.text(0),
            .title = rows.text(1),
            .path = rows.text(2),
            .codec = rows.text(3),
            .artworkKey = rows.text(4),
            .width = static_cast<int>(rows.integer(5)),
            .height = static_cast<int>(rows.integer(6)),
            .durationMs = rows.integer(7),
            .positionMs = rows.integer(8),
            .lastWatchedMs = rows.integer(9),
            .watched = rows.integer(10) != 0,
        });
    }
    return result;
}

void SqliteLibraryStore::addCopy(const FileStamp &stamp, const QByteArray &hash, const KnownFile &original)
{
    TrackMetadata audio;
    Statement source = m_db.prepare(QStringLiteral(
        "SELECT audio_codec, sample_rate, bit_depth, channels, bitrate FROM media_files WHERE id = ?"));
    if (source.bind(1, original.id).step()) {
        audio.codec = source.text(0);
        audio.sampleRate = static_cast<int>(source.integer(1));
        audio.bitDepth = static_cast<int>(source.integer(2));
        audio.channels = static_cast<int>(source.integer(3));
        audio.bitrate = static_cast<int>(source.integer(4));
    }
    const QString fileId = EntityId::create().toString();
    saveFile(fileId, original.entityId, stamp, hash, audio);
    m_db.prepare(QStringLiteral("UPDATE media_files SET (audio_codec, video_codec, width, height) = "
                                "(SELECT audio_codec, video_codec, width, height FROM media_files WHERE id = ?1) "
                                "WHERE id = ?2"))
        .bind(1, original.id).bind(2, fileId).step();
}

void SqliteLibraryStore::setMissing(const QString &fileId, bool missing)
{
    if (missing) {
        m_db.prepare(QStringLiteral("UPDATE media_files SET missing_since = ? WHERE id = ?"))
            .bind(1, now()).bind(2, fileId).step();
    } else {
        m_db.prepare(QStringLiteral("UPDATE media_files SET missing_since = NULL, last_seen_at = ? WHERE id = ?"))
            .bind(1, now()).bind(2, fileId).step();
    }
}

QList<GroupItem> SqliteLibraryStore::groups(GroupKind kind, const LibraryFilter &filter)
{
    // The filter decides which groups appear; counts and durations always
    // describe the whole group.
    const Condition condition = matching(filter);
    const QString present = matching({}).sql;
    QString link;        // Joins tracks `t` to their groups.
    QString groupColumn; // The group's ID within that join.
    QString sql;
    switch (kind) {
    case GroupKind::Album:
        groupColumn = QStringLiteral("t.album_id");
        sql = QStringLiteral(
            "SELECT g.id, g.title, coalesce(ar.name, min(t.artist_text)), "
            "  ar.id IS NULL AND (g.is_compilation OR min(t.artist_text) <> max(t.artist_text)), "
            "  max(t.year), count(*), sum(t.duration_ms) "
            "FROM albums g JOIN tracks t ON t.album_id = g.id LEFT JOIN artists ar ON ar.id = g.album_artist_id "
            "WHERE %1 AND g.id IN (SELECT t.album_id FROM tracks t WHERE %2) "
            "GROUP BY g.id ORDER BY g.sort_title, g.id");
        break;
    case GroupKind::Artist:
        link = QStringLiteral("JOIN track_artists x ON x.track_id = t.id ");
        groupColumn = QStringLiteral("x.artist_id");
        sql = QStringLiteral(
            "SELECT g.id, g.name, '', 0, 0, count(*), sum(t.duration_ms) "
            "FROM artists g JOIN track_artists x ON x.artist_id = g.id JOIN tracks t ON t.id = x.track_id "
            "WHERE %1 AND g.id IN (SELECT x.artist_id FROM track_artists x JOIN tracks t ON t.id = x.track_id WHERE %2) "
            "GROUP BY g.id ORDER BY g.sort_name, g.id");
        break;
    case GroupKind::Genre:
        link = QStringLiteral("JOIN track_genres x ON x.track_id = t.id ");
        groupColumn = QStringLiteral("x.genre_id");
        sql = QStringLiteral(
            "SELECT g.id, g.name, '', 0, 0, count(*), sum(t.duration_ms) "
            "FROM genres g JOIN track_genres x ON x.genre_id = g.id JOIN tracks t ON t.id = x.track_id "
            "WHERE %1 AND g.id IN (SELECT x.genre_id FROM track_genres x JOIN tracks t ON t.id = x.track_id WHERE %2) "
            "GROUP BY g.id ORDER BY g.match_key");
        break;
    }

    QList<GroupItem> result;
    Statement rows = m_db.prepare(sql.arg(present, condition.sql));
    bindAll(rows, condition.values);
    while (rows.step()) {
        const bool variousArtists = rows.integer(3) != 0;
        result.append({
            .id = rows.text(0),
            .title = rows.text(1),
            .subtitle = variousArtists ? QString() : rows.text(2),
            .variousArtists = variousArtists,
            .year = static_cast<int>(rows.integer(4)),
            .trackCount = static_cast<int>(rows.integer(5)),
            .durationMs = rows.integer(6),
        });
    }

    // The picture of the first track that has one stands for the group: with
    // min(), SQLite takes the other columns from that same row.
    QHash<QString, QString> artwork;
    Statement pictures = m_db.prepare(QStringLiteral(
        "SELECT %1, a.cache_key, min(ifnull(t.disc_number, 1) * 1000 + ifnull(t.track_number, 999)) "
        "FROM entity_artwork ea JOIN artwork a ON a.id = ea.artwork_id JOIN tracks t ON t.id = ea.entity_id %2"
        "WHERE %3 AND %1 IN (SELECT %1 FROM tracks t %2WHERE %4) GROUP BY %1")
        .arg(groupColumn, link, present, condition.sql));
    bindAll(pictures, condition.values);
    while (pictures.step())
        artwork.insert(pictures.text(0), pictures.text(1));
    for (GroupItem &item : result)
        item.artworkKey = artwork.value(item.id);
    return result;
}

QList<TrackItem> SqliteLibraryStore::tracks(const LibraryFilter &filter, const std::optional<GroupRef> &group)
{
    Condition condition = matching(filter);
    QString order = QStringLiteral("t.sort_title, t.id");
    if (group) {
        order = QStringLiteral("ifnull(t.disc_number, 1), ifnull(t.track_number, 9999), t.sort_title, t.id");
        if (group->kind != GroupKind::Album)
            order.prepend(QStringLiteral("al.sort_title, al.id, "));
        switch (group->kind) {
        case GroupKind::Album:
            condition.sql += QStringLiteral(" AND t.album_id = ?");
            break;
        case GroupKind::Artist:
            condition.sql += QStringLiteral(" AND t.id IN (SELECT track_id FROM track_artists WHERE artist_id = ?)");
            break;
        case GroupKind::Genre:
            condition.sql += QStringLiteral(" AND t.id IN (SELECT track_id FROM track_genres WHERE genre_id = ?)");
            break;
        }
        condition.values.append(group->id);
    }

    Statement rows = m_db.prepare(selectTracks() + QStringLiteral("WHERE %1 ORDER BY %2").arg(condition.sql, order));
    bindAll(rows, condition.values);
    QList<TrackItem> result;
    while (rows.step())
        result.append(readTrack(rows));
    return result;
}

std::optional<ArtistRef> SqliteLibraryStore::findArtist(const QString &name)
{
    Statement known = m_db.prepare(QStringLiteral("SELECT id, name FROM artists WHERE match_key = ?"));
    if (known.bind(1, searchText(name)).step())
        return ArtistRef{known.text(0), known.text(1)};
    Statement first = m_db.prepare(QStringLiteral(
        "SELECT ar.id, ar.name FROM tracks t JOIN track_artists x ON x.track_id = t.id JOIN artists ar ON ar.id = x.artist_id "
        "WHERE t.artist_text = ? ORDER BY x.position LIMIT 1"));
    if (first.bind(1, name).step())
        return ArtistRef{first.text(0), first.text(1)};
    return std::nullopt;
}

QList<FormatCount> SqliteLibraryStore::formats()
{
    QList<FormatCount> result;
    Statement rows = m_db.prepare(QStringLiteral(
        "SELECT audio_codec, count(DISTINCT entity_id) FROM media_files "
        "WHERE missing_since IS NULL AND audio_codec IS NOT NULL GROUP BY audio_codec ORDER BY 2 DESC, 1"));
    while (rows.step())
        result.append({rows.text(0), static_cast<int>(rows.integer(1))});
    return result;
}

} // namespace tempest
