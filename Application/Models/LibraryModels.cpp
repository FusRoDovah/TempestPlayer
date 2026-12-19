#include "LibraryModels.h"

#include <algorithm>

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
    ArtistsRole,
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
    case ArtistsRole: return track.artists;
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
        {ArtistsRole, "artists"},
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

QString videoQualityText(int width, int height, const QString &codec)
{
    static const QHash<QString, QString> codecs{
        {QStringLiteral("h264"), QStringLiteral("H.264")},
        {QStringLiteral("mpeg4"), QStringLiteral("MPEG-4")},
        {QStringLiteral("mpeg2video"), QStringLiteral("MPEG-2")},
    };
    QStringList details;
    if (height > 0) {
        // Films are often cropped, so the width says more than the height.
        const int lines = width >= 3800 ? 2160 : width >= 2500 ? 1440 : width >= 1900 ? 1080
                        : width >= 1260 ? 720 : height;
        details << QStringLiteral("%1p").arg(std::max(lines, std::min(height, 2160)));
    }
    if (!codec.isEmpty())
        details << codecs.value(codec, codec.toUpper());
    return details.join(u' ');
}

} // namespace tempest
