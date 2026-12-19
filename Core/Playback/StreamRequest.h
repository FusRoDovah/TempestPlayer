#pragma once

#include <QList>
#include <QMap>
#include <QString>
#include <QUrl>

namespace tempest {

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
    bool operator==(const StreamRequest &) const = default;
};

} // namespace tempest
