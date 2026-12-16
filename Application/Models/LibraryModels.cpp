#include "LibraryModels.h"

namespace tempest {
namespace {

enum Role {
    IdRole = Qt::UserRole,
    TitleRole,
    SubtitleRole,
    VariousArtistsRole,
    ArtworkKeyRole,
    YearRole,
    TrackCountRole,
    ArtistRole,
    AlbumRole,
    QualityRole,
    TrackNumberRole,
    DurationRole,
};

} // namespace

QVariant GroupListModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};
    const GroupItem &group = m_items.at(index.row());
    switch (role) {
    case IdRole: return group.id;
    case TitleRole: return group.title;
    case SubtitleRole: return group.subtitle;
    case VariousArtistsRole: return group.variousArtists;
    case ArtworkKeyRole: return group.artworkKey;
    case YearRole: return group.year;
    case TrackCountRole: return group.trackCount;
    }
    return {};
}

QHash<int, QByteArray> GroupListModel::roleNames() const
{
    return {
        {IdRole, "groupId"},
        {TitleRole, "title"},
        {SubtitleRole, "subtitle"},
        {VariousArtistsRole, "variousArtists"},
        {ArtworkKeyRole, "artworkKey"},
        {YearRole, "year"},
        {TrackCountRole, "trackCount"},
    };
}

QVariant TrackListModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};
    const TrackItem &track = m_items.at(index.row());
    switch (role) {
    case IdRole: return track.id;
    case TitleRole: return track.title;
    case ArtistRole: return track.artist;
    case AlbumRole: return track.album;
    case ArtworkKeyRole: return track.artworkKey;
    case QualityRole: return qualityText(track);
    case TrackNumberRole: return track.trackNumber;
    case DurationRole: return track.durationMs;
    }
    return {};
}

QHash<int, QByteArray> TrackListModel::roleNames() const
{
    return {
        {IdRole, "trackId"},
        {TitleRole, "title"},
        {ArtistRole, "artist"},
        {AlbumRole, "album"},
        {ArtworkKeyRole, "artworkKey"},
        {QualityRole, "quality"},
        {TrackNumberRole, "trackNumber"},
        {DurationRole, "durationMs"},
    };
}

QString qualityText(const TrackItem &track)
{
    QString text = track.codec;
    if (track.bitDepth > 0)
        text += QStringLiteral(" %1-bit").arg(track.bitDepth);
    if (track.sampleRate > 0)
        text += QStringLiteral(" · %1 kHz").arg(track.sampleRate / 1000.0);
    return text;
}

} // namespace tempest
