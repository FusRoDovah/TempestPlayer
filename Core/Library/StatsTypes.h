#pragma once

#include <QList>
#include <QString>

namespace tempest {

enum class PlaySource { Music, Video, YouTube };

struct PlayedTime {
    qint64 startedAtMs = 0;
    qint64 playedMs = 0;
    PlaySource source = PlaySource::Music;
};

struct RankedItem {
    QString trackId; ///< Only for songs of the library.
    QString title;
    QString subtitle;
    QString artworkKey;
    int plays = 0; ///< At least half a minute, or to the end.
    qint64 playedMs = 0;
};

/// What was played in a period of time, from the history.
struct ListeningStats {
    QList<PlayedTime> plays; ///< Oldest first.
    QList<RankedItem> tracks;
    QList<RankedItem> artists; ///< A song counts for each of its artists.
    QList<RankedItem> albums;
    QList<RankedItem> videos;
};

} // namespace tempest
