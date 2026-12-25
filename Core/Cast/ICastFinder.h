#pragma once

#include <QList>
#include <QString>

#include <functional>
#include <optional>

namespace tempest {

/// A character and those who play or voice it.
struct CastRole {
    struct Actor {
        QString name;
        QString language; ///< Such as "Japanese"; empty if not stated.
        QString picture;  ///< A web address, as below; can be empty.
    };
    QString character; ///< Empty if only the actor is known.
    QString picture;
    bool isMain = false;
    bool isVoice = false;
    QList<Actor> actors; ///< Can be empty for anime.
};

struct Cast {
    QString title; ///< As the service calls what was found.
    int year = 0;  ///< 0 if not known.
    QString service;
    QString page;  ///< About the title at the service; can be empty.
    QList<CastRole> roles; ///< The most important first; empty if nothing was found.
};

/// Finds out who plays or voices whom in a film or series.
class ICastFinder {
public:
    struct Query {
        QString title;
        QString imdb;     ///< Such as "tt0903747"; surer than the title. Can be empty.
        bool isFilm = false;
        int season = 1;
        int episodes = 0; ///< Of the season; tells remakes apart. 0 if not known.
    };
    /// Nothing if a service could not be reached and it may be tried again.
    using Done = std::function<void(const std::optional<Cast> &cast)>;

    virtual ~ICastFinder() = default;
    /// One at a time: replaces a search that is still running, which is then
    /// never answered.
    virtual void find(const Query &query, Done done) = 0;
    virtual void cancel() = 0;
};

} // namespace tempest
