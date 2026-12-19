#pragma once

#include "Library/LibraryTypes.h"

namespace tempest {

struct PlaylistItem {
    QString id;
    QString name;
    QString codec; ///< Empty if the tracks have different formats.
    int trackCount = 0;
    qint64 durationMs = 0;
};

/// A track's place in a playlist. A playlist may contain a track twice.
struct PlaylistEntry {
    QString id;
    TrackItem track;
};

/// How far a video was watched.
struct VideoProgress {
    qint64 positionMs = 0; ///< Where to continue; 0 for the beginning.
    bool watched = false;
};

enum class MediaKind { Music, Video };

struct HistoryItem {
    QString id;
    QString trackId;  ///< Empty if the item is not in the library.
    QString path;     ///< Empty for network sources, whose address may be secret.
    QString title;
    QString subtitle;
    QString artworkKey;
    MediaKind kind = MediaKind::Music;
    qint64 startedAtMs = 0;
    qint64 playedMs = 0;
    qint64 endPositionMs = 0;
    qint64 durationMs = 0;
    bool completed = false;
    QStringList artists; ///< Only read: the song's artists in the library.
};

} // namespace tempest
