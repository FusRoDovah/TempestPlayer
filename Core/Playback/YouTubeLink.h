#pragma once

#include <QString>
#include <QUrl>

#include <optional>

namespace tempest {

/// What a link to YouTube points at: a video, a playlist, or a video in one.
struct YouTubeLink {
    QString videoId;
    QString listId;
    qint64 startMs = 0;

    /// Nothing if the address is not a YouTube video or playlist.
    static std::optional<YouTubeLink> parse(const QUrl &address);
    /// The plain address, without tracking parameters and the start time.
    QUrl address() const;
};

} // namespace tempest
