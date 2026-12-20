#pragma once

#include <QString>

#include <functional>
#include <optional>

namespace tempest {

/// Finds a song's lyrics on the internet.
class ILyricsFinder {
public:
    struct Song {
        QString artist;
        QString album; ///< May be empty.
        QString title;
        qint64 durationMs = 0;
    };
    /// Lyrics for parseLyrics(), an empty text if there are none, or nothing
    /// if the search did not work and may be tried again.
    using Done = std::function<void(const std::optional<QString> &lyrics)>;

    virtual ~ILyricsFinder() = default;
    /// Replaces a search that is still running; that one is never answered.
    virtual void find(const Song &song, Done done) = 0;
    virtual void cancel() = 0;
};

} // namespace tempest
