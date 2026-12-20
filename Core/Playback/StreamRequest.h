#pragma once

#include <QList>
#include <QMap>
#include <QString>
#include <QUrl>

namespace tempest {

/// The episode that a stream shows, as far as its website says.
struct StreamedEpisode {
    QString series;
    int season = 0; ///< 0 if not stated.
    int number = 0; ///< 0 if not known.
    int last = 0;   ///< The highest number in the list of that season.
    bool operator==(const StreamedEpisode &) const = default;
};

/// A stream that needs more than its address.
struct StreamRequest {
    struct Track {
        QUrl source;
        QString label;
        bool operator==(const Track &) const = default;
    };

    QUrl source;
    QString title;
    QMap<QString, QString> headers; ///< Some servers ask where a viewer comes from.
    QList<Track> subtitles;         ///< Kept in files of their own.
    QList<Track> audio;
    StreamedEpisode episode = {};
    bool operator==(const StreamRequest &) const = default;
};

} // namespace tempest
