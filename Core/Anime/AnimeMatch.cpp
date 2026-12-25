#include "AnimeMatch.h"

#include "Library/VideoName.h"

#include <QMap>
#include <QRegularExpression>
#include <QSet>

#include <tuple>

namespace tempest {
namespace {

/// One way to understand a title.
struct Reading {
    QString key;
    int season = 1;
};

struct Title {
    QList<Reading> readings; ///< The first is the title as it is.
    int part = 1;
    int year = 0;
};

int seasonNumber(const QRegularExpressionMatch &match)
{
    static const QStringList roman{QStringLiteral("II"), QStringLiteral("III"), QStringLiteral("IV"), QStringLiteral("V"),
                                   QStringLiteral("VI"), QStringLiteral("VII"), QStringLiteral("VIII"), QStringLiteral("IX")};
    const QString number = match.captured(match.lastCapturedIndex());
    const qsizetype index = roman.indexOf(number);
    return index >= 0 ? int(index) + 2 : number.toInt();
}

/// Understands "Name 2nd Season Part 2", "Name II", "Name 2" and "Name (2019)".
Title read(const QString &text)
{
    static const QRegularExpression year(QStringLiteral(R"(\s*\(?((?:19|20)\d\d)\)?$)"));
    static const QRegularExpression part(QStringLiteral(R"([\s:,-]+(?:part|cour)\s+(\d)(?:\s*[&+-]\s*\d)?$)"),
                                         QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression season(
        QStringLiteral(R"([\s:,-]+(?:season\s*(\d{1,2})|(\d{1,2})(?:st|nd|rd|th)\s+season|s(\d{1,2})|)"
                       R"((?-i:(II|III|IV|V|VI|VII|VIII|IX))|([2-9]))$)"),
        QRegularExpression::CaseInsensitiveOption);

    Title result;
    result.readings.append({videoTitleKey(text)});
    QString rest = text.trimmed();
    int number = 1;
    if (const auto match = year.match(rest); match.hasMatch() && match.capturedStart() > 0) {
        result.year = match.captured(1).toInt();
        rest.truncate(match.capturedStart());
    }
    if (const auto match = part.match(rest); match.hasMatch() && match.capturedStart() > 0) {
        result.part = match.captured(1).toInt();
        rest.truncate(match.capturedStart());
    }
    if (const auto match = season.match(rest); match.hasMatch() && match.capturedStart() > 0) {
        number = seasonNumber(match);
        rest.truncate(match.capturedStart());
    }
    if (const QString key = videoTitleKey(rest); key != result.readings.constFirst().key)
        result.readings.append({key, number});
    return result;
}

/// An entry with its titles understood.
struct Candidate {
    const AnimeEntry *entry;
    QList<Reading> names;
    QList<Reading> synonyms;
    int part = 1;
};

Candidate candidateOf(const AnimeEntry &entry)
{
    Candidate result{.entry = &entry, .names = {}, .synonyms = {}};
    const auto add = [&](const QStringList &texts, QList<Reading> &readings) {
        for (const QString &text : texts) {
            const Title title = read(text);
            readings.append(title.readings);
            result.part = std::max(result.part, title.part);
        }
    };
    add(entry.names, result.names);
    add(entry.synonyms, result.synonyms);
    return result;
}

bool contains(const QList<Reading> &readings, const QList<Reading> &wanted)
{
    return std::ranges::any_of(readings, [&](const Reading &reading) {
        return std::ranges::any_of(wanted, [&](const Reading &other) { return reading.key == other.key && reading.season == other.season; });
    });
}

bool isFilm(const AnimeEntry &entry)
{
    return entry.format == AnimeEntry::Format::Film || entry.format == AnimeEntry::Format::Other;
}

std::optional<AnimeMatch> bestOf(const QList<Candidate> &candidates, const QList<Reading> &wanted, const QList<Reading> &related, int year,
                                 int lastEpisode)
{
    struct Found {
        const Candidate *candidate;
        int rank; ///< How reliable the title is.
    };
    QList<Found> found;
    for (const Candidate &candidate : candidates) {
        if (year > 0 && candidate.entry->year > 0 && qAbs(candidate.entry->year - year) > 1)
            continue;
        const int rank = contains(candidate.names, wanted) ? 0 : contains(candidate.synonyms, wanted) ? 1
                       : contains(candidate.names + candidate.synonyms, related) ? 2 : -1;
        if (rank >= 0)
            found.append({&candidate, rank});
    }
    const auto partsOf = [&](const Found &first) {
        QMap<int, AnimeEntry> parts{{first.candidate->part, *first.candidate->entry}};
        for (const Found &other : found) {
            const int part = other.candidate->part;
            if (part > first.candidate->part && other.candidate->entry->format == first.candidate->entry->format && !parts.contains(part))
                parts.insert(part, *other.candidate->entry);
        }
        return parts.values();
    };
    const auto episodesOf = [&](const Found &first) {
        int sum = 0;
        for (const AnimeEntry &part : partsOf(first)) {
            if (part.episodes == 0)
                return 0;
            sum += part.episodes;
        }
        return sum;
    };
    const auto order = [&](const Found &item) {
        const int episodes = episodesOf(item);
        return std::tuple(item.candidate->part, item.rank, episodes > 0 && episodes < lastEpisode, item.candidate->entry->format);
    };
    const auto best = std::ranges::min_element(found, {}, order);
    if (best == found.cend())
        return std::nullopt;
    return AnimeMatch{.entry = *best->candidate->entry, .episodes = episodesOf(*best), .parts = partsOf(*best)};
}

} // namespace

bool isAnimeCountry(const QString &countries)
{
    if (countries.contains(u"Japan") || countries.contains(u"China"))
        return true;
    // The first is the main one: much western animation is drawn in Korea.
    return countries.startsWith(u"South Korea") || countries.startsWith(u"Taiwan") || countries.startsWith(u"Hong Kong");
}

QString withoutSeason(const QString &title)
{
    static const QRegularExpression end(
        QStringLiteral(R"([\s:,-]+(?:(?:season\s*\d{1,2}|\d{1,2}(?:st|nd|rd|th)\s+season|(?:the )?final season)(?:[\s:,-]+part\s+\d.*)?|part\s+\d)$)"),
        QRegularExpression::CaseInsensitiveOption);
    return QString(title).remove(end);
}

std::optional<AnimeMatch> matchAnime(const QString &title, int season, int lastEpisode, const QList<AnimeEntry> &entries)
{
    QList<Candidate> candidates;
    for (const AnimeEntry &entry : entries) {
        if (!isFilm(entry))
            candidates.append(candidateOf(entry));
    }
    const Title wanted = read(title);
    const auto find = [&](int number, int last, const QList<Reading> &related) {
        const QList<Reading> asIs{{wanted.readings.constFirst().key, number}};
        QList<Reading> split;
        for (const Reading &reading : wanted.readings.mid(1)) {
            if (reading.season == 1 || number == 1)
                split.append({reading.key, reading.season == 1 ? number : reading.season});
        }
        // "Name 2nd Season - 05" is found with all parts of that season. But
        // the second season of "Name No. 8" is not the eighth of "Name No.".
        std::optional<AnimeMatch> match = split.isEmpty() ? std::nullopt : bestOf(candidates, split, {}, wanted.year, last);
        return match ? match : bestOf(candidates, asIs, related, 0, last);
    };

    const std::optional<AnimeMatch> first = find(1, season == 1 ? lastEpisode : 0, {});
    if (season == 1)
        return first;
    QList<Reading> related;
    if (first && season > 1) {
        // Later seasons can be listed under another of its names.
        const Candidate names = candidateOf(first->entry);
        for (const Reading &reading : names.names + names.synonyms) {
            if (reading.season == 1)
                related.append({reading.key, season});
        }
    }
    std::optional<AnimeMatch> match = season > 1 ? find(season, lastEpisode, related) : std::nullopt;
    if (!match && first)
        match = AnimeMatch{.entry = first->entry, .episodes = 0, .ofSeason = false};
    return match;
}

} // namespace tempest
