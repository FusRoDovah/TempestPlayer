#pragma once

#include <QList>
#include <QString>

#include <functional>
#include <optional>

namespace tempest {

/// A title that belongs to another one, such as its sequel.
struct RelatedTitle {
    int id = 0;
    QString title;
    QString relation; ///< In the words of the service, such as "SIDE_STORY".
    QString format;   ///< Likewise, such as "TV" or "NOVEL".
    int year = 0;     ///< 0 if not known.
    QString picture;  ///< A web address; can be empty.
    QString page;     ///< At the service; can be empty.
    bool isAnime = true; ///< Otherwise something to read.
};

struct Related {
    QString title; ///< As the service calls what was found; empty if nothing was.
    int year = 0;  ///< 0 if not known.
    QString page;
    QList<RelatedTitle> titles; ///< The closest first.
};

/// Finds the sequels, films and other titles that belong to an anime.
class IRelatedFinder {
public:
    struct Query {
        int id = 0; ///< At the service; if it is known, nothing else is needed.
        QString title;
        QString imdb; ///< Can be empty.
        bool isFilm = false;
        int season = 1;
        int episodes = 0; ///< Of the season; tells remakes apart. 0 if not known.
    };
    /// Nothing if the service could not be reached and it may be tried again.
    using Done = std::function<void(const std::optional<Related> &related)>;

    virtual ~IRelatedFinder() = default;
    /// One at a time: replaces a search that is still running, which is then
    /// never answered.
    virtual void find(const Query &query, Done done) = 0;
    virtual void cancel() = 0;
};

} // namespace tempest
