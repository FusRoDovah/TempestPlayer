#pragma once

#include "Anime/AnimeMatch.h"

#include <QUrl>

#include <functional>
#include <optional>

namespace tempest {

/// Finds anime on the internet.
class IAnimeFinder {
public:
    struct Query {
        QString title;
        int id = 0; ///< Asks for this entry instead of a title.
    };
    /// Nothing if the search did not work and may be tried again.
    using Done = std::function<void(const std::optional<QList<AnimeEntry>> &entries)>;
    /// A file, or empty if the cover could not be loaded.
    using CoverDone = std::function<void(const QUrl &cover)>;

    virtual ~IAnimeFinder() = default;
    /// One at a time: replaces a search that is still running, which is then
    /// never answered.
    virtual void find(const Query &query, Done done) = 0;
    virtual void cancel() = 0;
    /// Can run several times at once and next to a search.
    virtual void loadCover(const AnimeEntry &entry, CoverDone done) = 0;
};

} // namespace tempest
