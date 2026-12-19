#pragma once

#include <QString>

#include <functional>
#include <optional>

namespace tempest {

/// Finds a public picture for a song on the internet.
class ICoverFinder {
public:
    struct Song {
        QString artist;
        QString album; ///< May be empty.
        QString title;
    };
    /// An https address, an empty text if there is no picture, or nothing if
    /// the search did not work and may be tried again.
    using Done = std::function<void(const std::optional<QString> &address)>;

    virtual ~ICoverFinder() = default;
    /// Replaces a search that is still running; that one is never answered.
    virtual void find(const Song &song, Done done) = 0;
};

} // namespace tempest
