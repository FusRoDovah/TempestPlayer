#include "Controllers/AnimeController.h"

#include "Anime/EpisodeLabel.h"
#include "Controllers/VideoController.h"
#include "Library/VideoName.h"

#include <QJsonArray>

namespace tempest {
namespace {

const QString kOnlineKey = QStringLiteral("anime.online");
const QString kChoicesKey = QStringLiteral("anime.choices");
const QString kStreamedKey = QStringLiteral("anime.streamed");
const QString kTitlesKey = QStringLiteral("anime.titles");
const QString kNone = QStringLiteral("none");
constexpr int kSecondsUntilRetry = 60;

QString formatName(AnimeEntry::Format format)
{
    switch (format) {
    case AnimeEntry::Format::Series: return AnimeController::tr("TV series");
    case AnimeEntry::Format::Web: return AnimeController::tr("Web series");
    case AnimeEntry::Format::Short: return AnimeController::tr("Short series");
    case AnimeEntry::Format::Ova: return AnimeController::tr("OVA");
    case AnimeEntry::Format::Special: return AnimeController::tr("Special");
    case AnimeEntry::Format::Film: return AnimeController::tr("Film");
    case AnimeEntry::Format::Other: break;
    }
    return {};
}

int lastEpisode(const SeriesItem &series, int season)
{
    int last = 0;
    for (const VideoItem &video : series.episodes) {
        if (video.name.season == season)
            last = std::max({last, int(video.name.episode), video.name.lastEpisode});
    }
    return last;
}

} // namespace

AnimeController::AnimeController(VideoController &videos, ISettingsStore &settings, IAnimeFinder &finder, QObject *parent)
    : QObject(parent), m_videos(videos), m_settings(settings), m_finder(finder), m_online(settings.value(kOnlineKey, false).toBool()),
      m_titles(Titles(std::clamp(settings.value(kTitlesKey).toInt(), int(FileTitles), int(JapaneseTitles)))),
      m_choices(settings.value(kChoicesKey).toObject())
{
    // Several things often change at once.
    m_update.setSingleShot(true);
    connect(&m_update, &QTimer::timeout, this, &AnimeController::update);
    connect(&videos, &VideoController::changed, this, &AnimeController::refresh);
    connect(videos.opened(), &SeriesController::changed, this, &AnimeController::update);
    refresh();
}

void AnimeController::setOnline(bool online)
{
    if (online == m_online)
        return;
    m_online = online;
    m_settings.setValue(kOnlineKey, online);
    if (!online)
        forget();
    emit onlineChanged();
    refresh();
}

void AnimeController::setTitles(Titles titles)
{
    if (titles == m_titles)
        return;
    m_titles = titles;
    m_settings.setValue(kTitlesKey, int(titles));
    emit titlesChanged();
    update();
}

QString AnimeController::titleFor(const SeriesItem &series)
{
    // The first season has the name of the whole series.
    std::optional<AnimeMatch> anime = match(series, 1);
    const bool isFirst = anime && anime->ofSeason;
    if (!isFirst)
        anime = match(series, series.episodes.constFirst().name.season);
    if (!anime)
        return {};
    const QString title = titleOf(anime->entry);
    return isFirst ? title : withoutSeason(title);
}

QString AnimeController::titleOf(const AnimeEntry &entry) const
{
    if (m_titles == FileTitles)
        return {};
    const QStringList best = m_titles == EnglishTitles ? QStringList{entry.english, entry.romaji}
                           : m_titles == RomajiTitles  ? QStringList{entry.romaji, entry.english}
                                                       : QStringList{entry.native, entry.romaji};
    return best.constFirst().isEmpty() ? best.constLast() : best.constFirst();
}

int AnimeController::waiting() const
{
    return int(std::ranges::count(m_jobs, Job::Series, &Job::kind));
}

void AnimeController::forget()
{
    m_finder.cancel();
    m_isBusy = false;
    m_failed = false;
    m_jobs.clear();
    m_found.clear();
    m_matches.clear();
    m_entries.clear();
    m_covers.clear();
    ++m_session;
    clearSearch();
}

void AnimeController::refresh()
{
    if (m_online) {
        const auto isKnown = [this](const Job &job) {
            return std::ranges::any_of(m_jobs, [&](const Job &other) {
                return other.kind == job.kind && other.seriesId == job.seriesId && other.query.id == job.query.id;
            });
        };
        const auto add = [&](const Job &job) {
            if (!isKnown(job))
                m_jobs.append(job);
        };
        for (const SeriesItem &series : m_videos.allSeries()) {
            const QJsonObject choice = choiceFor(series.id);
            if (choice.contains(kNone))
                continue;
            for (const QJsonValue &id : choice) {
                if (!m_entries.contains(id.toInt()))
                    add({.kind = Job::Entry, .query = {.title = {}, .id = id.toInt()}});
            }
            if (!m_found.contains(series.id))
                add({.kind = Job::Series, .query = {.title = series.fileTitle}, .seriesId = series.id});
        }
        if (m_failed && m_retryFrom.hasExpired())
            m_failed = false;
    }
    emit stateChanged();
    m_update.start();
    work();
}

void AnimeController::retry()
{
    m_retryFrom.setRemainingTime(0);
    refresh();
}

void AnimeController::work()
{
    if (m_isBusy || m_failed || m_jobs.isEmpty())
        return;
    m_isBusy = true;
    const Job job = m_jobs.constFirst();
    m_finder.find(job.query, [this, job](const std::optional<QList<AnimeEntry>> &entries) { finish(job, entries); });
}

void AnimeController::finish(const Job &job, const std::optional<QList<AnimeEntry>> &entries)
{
    m_isBusy = false;
    if (entries || job.kind == Job::Search)
        m_jobs.removeFirst();
    if (job.kind == Job::Search) {
        m_resultEntries = entries.value_or(QList<AnimeEntry>());
        QVariantList results;
        for (const AnimeEntry &entry : std::as_const(m_resultEntries)) {
            results.append(QVariantMap{
                {QStringLiteral("id"), entry.id},
                {QStringLiteral("title"), entry.title},
                {QStringLiteral("otherTitle"), entry.names.value(1)},
                {QStringLiteral("format"), formatName(entry.format)},
                {QStringLiteral("year"), entry.year},
                {QStringLiteral("episodes"), entry.episodes},
            });
        }
        setResults(results, entries ? Searched : SearchFailed);
    } else if (!entries) {
        m_failed = true;
        m_retryFrom.setRemainingTime(std::chrono::seconds(kSecondsUntilRetry));
    } else if (job.kind == Job::Title) {
        job.done(*entries);
    } else if (job.kind == Job::Entry) {
        // One that was deleted is remembered as empty, not asked for again.
        m_entries.insert(job.query.id, entries->value(0));
    } else {
        m_found.insert(job.seriesId, *entries);
        m_matches.remove(job.seriesId);
    }
    emit stateChanged();
    m_update.start();
    // Kept answers come at once; hundreds of them should not nest.
    QMetaObject::invokeMethod(this, &AnimeController::work, Qt::QueuedConnection);
}

QJsonObject AnimeController::choiceFor(const QString &seriesId) const
{
    return m_choices.value(seriesId).toObject();
}

const std::optional<AnimeMatch> &AnimeController::foundFor(const SeriesItem &series, int season)
{
    auto &known = m_matches[series.id];
    const std::pair key(season, lastEpisode(series, season));
    const auto at = known.constFind(key);
    return at != known.cend() ? *at : *known.insert(key, matchAnime(series.fileTitle, season, key.second, m_found.value(series.id)));
}

std::optional<AnimeMatch> AnimeController::match(const SeriesItem &series, int season)
{
    const QJsonObject choice = choiceFor(series.id);
    if (!m_online || choice.contains(kNone))
        return std::nullopt;
    const auto chosen = [&](const QJsonValue &id) { return m_entries.value(id.toInt()); };
    if (const AnimeEntry entry = chosen(choice.value(QString::number(season))); entry.id > 0)
        return AnimeMatch{.entry = entry, .episodes = entry.episodes, .parts = {entry}};
    std::optional<AnimeMatch> found = foundFor(series, season);
    if (!found || !found->ofSeason) {
        for (const QJsonValue &id : choice) {
            if (const AnimeEntry entry = chosen(id); entry.id > 0)
                return AnimeMatch{.entry = entry, .episodes = 0, .ofSeason = false};
        }
    }
    return found;
}

QVariantMap AnimeController::seriesWith(int id)
{
    for (const SeriesItem &series : m_videos.allSeries()) {
        QSet<int> seasons;
        for (const VideoItem &video : series.episodes)
            seasons.insert(video.name.season);
        for (const int season : std::as_const(seasons)) {
            const std::optional<AnimeMatch> found = match(series, season);
            if (found && std::ranges::any_of(found->parts, [id](const AnimeEntry &part) { return part.id == id; }))
                return {{QStringLiteral("series"), series.id}, {QStringLiteral("season"), season}};
        }
    }
    return {};
}

QUrl AnimeController::coverOf(const AnimeEntry &entry)
{
    if (!m_covers.contains(entry.id)) {
        m_covers.insert(entry.id, {});
        m_finder.loadCover(entry, [this, id = entry.id, session = m_session](const QUrl &cover) {
            if (session != m_session || cover.isEmpty())
                return;
            m_covers.insert(id, cover);
            m_update.start();
        });
    }
    return m_covers.value(entry.id);
}

void AnimeController::update()
{
    QHash<QString, QString> titles;
    if (m_titles != FileTitles) {
        for (const SeriesItem &series : m_videos.allSeries()) {
            if (const QString title = titleFor(series); !title.isEmpty())
                titles.insert(series.id, title);
        }
    }
    m_videos.setTitles(titles);

    QList<AnimeItem> items;
    for (const SeriesItem &series : m_videos.allSeries()) {
        // Specials are the last episodes.
        const std::optional<AnimeMatch> anime = match(series, series.episodes.constFirst().name.season);
        if (!anime)
            continue;
        items.append({.id = series.id,
                      .title = series.title,
                      .cover = coverOf(anime->entry),
                      .seasonCount = series.seasonCount(),
                      .episodeCount = int(series.episodes.size()),
                      .watchedCount = series.watchedCount()});
    }
    m_list.merge(items);

    QVariantMap details;
    const std::optional<SeriesItem> &opened = m_videos.opened()->current();
    if (const auto anime = opened ? match(*opened, m_videos.opened()->season()) : std::nullopt) {
        const AnimeEntry &entry = anime->entry;
        details = {
            {QStringLiteral("id"), entry.id},
            {QStringLiteral("title"), entry.title},
            {QStringLiteral("description"), entry.description},
            {QStringLiteral("cover"), coverOf(entry)},
            {QStringLiteral("format"), formatName(entry.format)},
            {QStringLiteral("year"), entry.year},
            {QStringLiteral("studio"), entry.studio},
            {QStringLiteral("score"), entry.score},
            {QStringLiteral("genres"), entry.genres},
            {QStringLiteral("episodes"), anime->episodes},
            {QStringLiteral("ofSeason"), anime->ofSeason},
            {QStringLiteral("address"), QUrl(QStringLiteral("https://anilist.co/anime/%1").arg(entry.id))},
        };
    }
    m_details = details;
    emit detailsChanged();
}

bool AnimeController::isChosen() const
{
    const std::optional<SeriesItem> &opened = m_videos.opened()->current();
    return opened && !choiceFor(opened->id).isEmpty();
}

void AnimeController::search(const QString &title)
{
    const QString text = title.simplified();
    if (!m_online || text.isEmpty())
        return;
    const bool isRunning = m_isBusy && m_jobs.constFirst().kind == Job::Search;
    if (isRunning) {
        m_finder.cancel();
        m_isBusy = false;
    }
    m_jobs.removeIf([](const Job &job) { return job.kind == Job::Search; });
    // Before everything that waits.
    m_jobs.insert(m_isBusy ? 1 : 0, {.kind = Job::Search, .query = {.title = text}});
    m_failed = false;
    setResults({}, Searching);
    emit stateChanged();
    work();
}

void AnimeController::identify(const StreamedEpisode &episode, std::function<void(const std::optional<Identified> &)> done)
{
    if (!m_online)
        return;
    if (!episode.mayBeAnime)
        return done(std::nullopt); // Another "One Piece", with actors.
    m_jobs.insert(m_isBusy ? 1 : 0, {.kind = Job::Title,
                                     .query = {.title = withoutDubNote(episode.series).simplified()},
                                     .done = [this, episode, done = std::move(done)](const QList<AnimeEntry> &entries) {
                                         done(identifyFrom(episode, entries));
                                     }});
    m_failed = false;
    work();
}

std::optional<AnimeController::Identified> AnimeController::identifyFrom(const StreamedEpisode &episode, const QList<AnimeEntry> &entries) const
{
    const QString title = withoutDubNote(episode.series);
    // "Name Season 2" with "S2 E5" is not the second season of that.
    const int season = episode.season > 0 && withoutSeason(title) == title ? episode.season : 1;
    AnimeMatch match = matchAnime(title, season, episode.last, entries).value_or(AnimeMatch{});
    if (match.parts.isEmpty()) {
        const QJsonArray chosen = m_settings.value(kStreamedKey).toObject().value(videoTitleKey(title)).toArray();
        if (chosen.isEmpty())
            return std::nullopt;
        AnimeEntry entry;
        entry.id = chosen.at(0).toInt();
        entry.title = title;
        entry.episodes = chosen.at(1).toInt();
        match = {.entry = entry, .episodes = entry.episodes, .parts = {entry}};
    }
    int number = episode.number;
    for (const AnimeEntry &part : std::as_const(match.parts)) {
        if (number < 1)
            break;
        if (part.episodes == 0 || number <= part.episodes)
            return Identified{part, number, match.episodes};
        number -= part.episodes;
    }
    return std::nullopt;
}

void AnimeController::rememberStreamed(const QString &series, int id, int episodes)
{
    QJsonObject all = m_settings.value(kStreamedKey).toObject();
    all.insert(videoTitleKey(withoutDubNote(series)), QJsonArray{id, episodes});
    m_settings.setValue(kStreamedKey, all);
}

QString AnimeController::plainTitle(const QString &title) const
{
    return withoutDubNote(title);
}

void AnimeController::clearSearch()
{
    if (m_isBusy && m_jobs.constFirst().kind == Job::Search) {
        m_finder.cancel();
        m_isBusy = false;
    }
    m_jobs.removeIf([](const Job &job) { return job.kind == Job::Search; });
    setResults({}, NotSearched);
    work();
}

void AnimeController::setResults(const QVariantList &results, SearchState state)
{
    if (state != Searched)
        m_resultEntries.clear();
    m_results = results;
    m_searchState = state;
    emit resultsChanged();
}

void AnimeController::choose(int id)
{
    const std::optional<SeriesItem> &opened = m_videos.opened()->current();
    const auto entry = std::ranges::find(m_resultEntries, id, &AnimeEntry::id);
    if (!opened || entry == m_resultEntries.cend())
        return;
    m_entries.insert(id, *entry);
    QJsonObject choice = choiceFor(opened->id);
    choice.remove(kNone);
    choice.insert(QString::number(m_videos.opened()->season()), id);
    m_choices.insert(opened->id, choice);
    store();
}

void AnimeController::dismiss()
{
    if (const std::optional<SeriesItem> &opened = m_videos.opened()->current()) {
        m_choices.insert(opened->id, QJsonObject{{kNone, true}});
        store();
    }
}

void AnimeController::decideAutomatically()
{
    if (const std::optional<SeriesItem> &opened = m_videos.opened()->current()) {
        m_choices.remove(opened->id);
        store();
    }
}

void AnimeController::store()
{
    m_settings.setValue(kChoicesKey, m_choices);
    update();
    refresh(); // There may be something to look up now.
}

} // namespace tempest
