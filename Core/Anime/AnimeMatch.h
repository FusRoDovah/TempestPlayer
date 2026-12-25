#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include <optional>

namespace tempest {

/// An anime as a service such as AniList lists it. Most seasons, and often
/// the parts of a season, are entries of their own.
struct AnimeEntry {
    enum class Format { Series, Web, Short, Ova, Special, Film, Other };

    int id = 0;
    QString title;        ///< To show.
    QString english;      ///< These three can be empty.
    QString romaji;       ///< Japanese in Latin letters.
    QString native;
    QStringList names;    ///< The official titles in several languages.
    QStringList synonyms; ///< Less reliable; different anime can share one.
    QString description;  ///< Plain text.
    QString coverAddress;
    Format format = Format::Other;
    int episodes = 0; ///< 0 if not known yet.
    int year = 0;     ///< 0 if not known.
    int score = 0;    ///< From 1 to 100; 0 if there is none.
    QStringList genres;
    QString studio;
};

struct AnimeMatch {
    AnimeEntry entry;
    int episodes = 0;     ///< Of the season with all its parts; 0 if not known.
    /// The entry and, if the season was split, its later parts. Empty if the
    /// entry is of another season.
    QList<AnimeEntry> parts = {};
    bool ofSeason = true; ///< Otherwise the entry is of another season.
};

/// The entry that is this season of a series, or at least this series. Only
/// titles that are the same count, because a wrong match is worse than none.
/// The last episode tells remakes apart.
std::optional<AnimeMatch> matchAnime(const QString &title, int season, int lastEpisode, const QList<AnimeEntry> &entries);

/// Whether AniList would list animation from there, such as "China, Japan".
bool isAnimeCountry(const QString &countries);

/// "Name" for "Name Season 2" and "Name 2nd Season Part 2".
QString withoutSeason(const QString &title);

} // namespace tempest
