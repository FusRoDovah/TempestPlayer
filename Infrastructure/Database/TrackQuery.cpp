#include "TrackQuery.h"

#include <QDir>

namespace tempest {
namespace {

std::optional<double> knownReal(const Statement &row, int column)
{
    return row.isNull(column) ? std::nullopt : std::optional(row.real(column));
}

} // namespace

QString selectNames(const QString &trackId)
{
    // No name contains this separator, unlike a comma.
    return QStringLiteral("(SELECT group_concat(ar.name, char(31) ORDER BY x.position) FROM track_artists x "
                          "JOIN artists ar ON ar.id = x.artist_id WHERE x.track_id = %1)").arg(trackId);
}

QStringList readNames(const QString &names)
{
    return names.split(QChar(31), Qt::SkipEmptyParts);
}

QString selectTracksAnd(const QString &extraColumns)
{
    // A track with several copies is listed once, with its best copy.
    return QStringLiteral(
        "SELECT t.id, t.title, t.artist_text, al.title, f.path, f.audio_codec, a.cache_key, t.disc_number, "
        "  t.track_number, f.sample_rate, f.bit_depth, t.duration_ms, t.rg_track_gain, t.rg_album_gain, %2%1 "
        "FROM tracks t "
        "JOIN media_files f ON f.id = (SELECT c.id FROM media_files c WHERE c.entity_id = t.id "
        "  AND c.missing_since IS NULL ORDER BY c.bit_depth DESC, c.bitrate DESC, c.path_key LIMIT 1) "
        "LEFT JOIN albums al ON al.id = t.album_id "
        "LEFT JOIN entity_artwork ea ON ea.entity_id = t.id AND ea.role = 'cover' "
        "LEFT JOIN artwork a ON a.id = ea.artwork_id ")
        .arg(extraColumns.isEmpty() ? QString() : QStringLiteral(", ") + extraColumns, selectNames(QStringLiteral("t.id")));
}

QString selectTracks()
{
    return selectTracksAnd({});
}

TrackItem readTrack(const Statement &row)
{
    return {
        .id = row.text(0),
        .title = row.text(1),
        .artist = row.text(2),
        .album = row.text(3),
        .path = row.text(4),
        .codec = row.text(5),
        .artworkKey = row.text(6),
        .discNumber = static_cast<int>(row.integer(7)),
        .trackNumber = static_cast<int>(row.integer(8)),
        .sampleRate = static_cast<int>(row.integer(9)),
        .bitDepth = static_cast<int>(row.integer(10)),
        .durationMs = row.integer(11),
        .trackGain = knownReal(row, 12),
        .albumGain = knownReal(row, 13),
        .artists = readNames(row.text(14)),
    };
}

QString pathKey(const QString &path)
{
    QString key = QDir::cleanPath(QDir::fromNativeSeparators(path)).toCaseFolded();
    while (key.endsWith(u'/'))
        key.chop(1);
    return key;
}

} // namespace tempest
