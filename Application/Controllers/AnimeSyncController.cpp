#include "Controllers/AnimeSyncController.h"

#include "Anime/EpisodeLabel.h"
#include "Controllers/AnimeController.h"
#include "Controllers/VideoController.h"
#include "Library/VideoName.h"

#include <QJsonArray>

#include <cmath>

namespace tempest {
namespace {

const QString kAgreedKey = QStringLiteral("anime.agreed");
const QString kStreamedKey = QStringLiteral("anime.streamed");
const QString kUserKey = QStringLiteral("anime.user");
constexpr qint64 kListLifetimeMs = 10 * 60 * 1000;
constexpr qint64 kFailurePauseMs = 60 * 1000;

using Remote = IAnimeAccount::Status;

} // namespace

AnimeSyncController::AnimeSyncController(AnimeController &anime, VideoController &videos, ISettingsStore &settings,
                                         IAnimeAccount &account, QObject *parent)
    : QObject(parent), m_anime(anime), m_videos(videos), m_settings(settings), m_account(account),
      m_agreed(settings.value(kAgreedKey).toObject())
{
    m_sync.setSingleShot(true);
    m_sync.setInterval(300);
    connect(&m_sync, &QTimer::timeout, this, &AnimeSyncController::sync);
    // Comes after every change in the library and of what is known about it.
    connect(&anime, &AnimeController::detailsChanged, this, [this] {
        updateSeason();
        m_sync.start();
    });
    connect(&account, &IAnimeAccount::signingInChanged, this, &AnimeSyncController::changed);
    connect(&account, &IAnimeAccount::problem, this, [this](const QString &text) {
        qWarning().noquote() << "AniList:" << text;
        m_problem = text;
        emit changed();
    });
    connect(&account, &IAnimeAccount::sessionChanged, this, [this] {
        resetSession();
        m_sync.start();
    });
    m_sync.start();
}

void AnimeSyncController::setClientId(const QString &clientId)
{
    if (clientId.trimmed() == m_account.clientId())
        return;
    m_account.setClientId(clientId);
    emit changed();
}

void AnimeSyncController::signIn()
{
    m_problem.clear();
    m_anime.setOnline(true);
    m_account.signIn();
    emit changed();
}

void AnimeSyncController::signOut()
{
    m_problem.clear();
    m_account.signOut();
}

void AnimeSyncController::resetSession()
{
    ++m_session;
    m_list.reset();
    m_streamed.clear();
    m_isLoading = false;
    m_saving = 0;
    m_lastFailure.invalidate();
    if (m_account.isSignedIn())
        m_problem.clear();
    emit changed();
    emit seasonChanged();
}

void AnimeSyncController::syncNow()
{
    m_listAge.invalidate();
    m_lastFailure.invalidate();
    sync();
}

void AnimeSyncController::sync()
{
    if (!m_account.isSignedIn() || !m_anime.isOnline() || isBusy())
        return;
    if (m_lastFailure.isValid() && m_lastFailure.elapsed() < kFailurePauseMs)
        return;
    if (!m_list || !m_listAge.isValid() || m_listAge.elapsed() > kListLifetimeMs)
        load();
    else
        apply();
}

void AnimeSyncController::load()
{
    m_isLoading = true;
    emit changed();
    m_account.loadList([this, session = m_session](const std::optional<IAnimeAccount::List> &list) {
        if (session != m_session)
            return;
        m_isLoading = false;
        if (!list) {
            m_lastFailure.start();
            retryLater();
            return emit changed();
        }
        m_problem.clear();
        m_lastFailure.invalidate();
        m_list = list;
        m_listAge.start();
        if (m_settings.value(kUserKey).toString() != list->userName) {
            // What was agreed with somebody else's list says nothing.
            m_agreed = {};
            m_settings.setValue(kAgreedKey, m_agreed);
            m_settings.setValue(kUserKey, list->userName);
        }
        emit changed();
        emit seasonChanged();
        apply();
    });
}

QHash<int, AnimeSyncController::Local> AnimeSyncController::localEntries() const
{
    QHash<int, Local> result;
    for (const SeriesItem &series : m_videos.allSeries()) {
        QMap<int, QList<VideoItem>> seasons;
        for (const VideoItem &video : series.episodes)
            seasons[video.name.season].append(video);
        for (auto season = seasons.cbegin(); season != seasons.cend(); ++season) {
            const std::optional<AnimeMatch> match = m_anime.match(series, season.key());
            if (!match)
                continue;
            int before = 0; // Episodes of earlier parts.
            for (const AnimeEntry &part : match->parts) {
                Local &local = result[part.id];
                local.entry = part;
                for (const VideoItem &video : *season) {
                    const int number = (video.name.lastEpisode > 0 ? video.name.lastEpisode : int(video.name.episode)) - before;
                    // Recaps such as 12.5 do not count there.
                    if (number < 1 || (part.episodes > 0 && number > part.episodes) || std::floor(video.name.episode) != video.name.episode)
                        continue;
                    if (video.watched)
                        local.watched = std::max(local.watched, number);
                    else if (video.positionMs == 0)
                        local.open.append({number, video.id});
                }
                before += part.episodes;
                if (part.episodes == 0)
                    break; // Nobody knows where the next part starts.
            }
        }
    }
    return result;
}

AnimeSyncController::Agreed AnimeSyncController::agreed(int id) const
{
    const QJsonArray numbers = m_agreed.value(QString::number(id)).toArray();
    return {numbers.at(0).toInt(), numbers.at(1).toInt()};
}

void AnimeSyncController::agree(int id, Agreed now)
{
    const Agreed before = agreed(id);
    if (now.here == before.here && now.there == before.there)
        return;
    m_agreed.insert(QString::number(id), QJsonArray{now.here, now.there});
    m_settings.setValue(kAgreedKey, m_agreed);
}

void AnimeSyncController::apply()
{
    if (!m_list || m_saving > 0 || saveStreamed())
        return;
    const QHash<int, Local> all = localEntries();
    QStringList watchedThere;
    for (auto local = all.cbegin(); local != all.cend(); ++local) {
        const int id = local.key();
        const auto remote = m_list->entries.constFind(id);
        const bool isListed = remote != m_list->entries.cend();
        const int there = isListed ? remote->progress : 0;
        const Agreed before = agreed(id);
        if (there > before.there) {
            for (const auto &[number, videoId] : local->open) {
                if (number <= there)
                    watchedThere.append(videoId);
            }
        }
        if (local->watched > before.here && local->watched > there && !(isListed && remote->status == Remote::Completed)) {
            agree(id, {before.here, there});
            save(id, progressChange(local->watched, local->entry.episodes, isListed ? &*remote : nullptr), local->watched);
            break; // The others follow when this is done.
        }
        agree(id, {local->watched, there});
    }
    if (!watchedThere.isEmpty())
        m_videos.setAllWatched(watchedThere);
}

IAnimeAccount::Change AnimeSyncController::progressChange(int watched, int episodes, const IAnimeAccount::Entry *there)
{
    IAnimeAccount::Change change{.status = {}, .progress = watched};
    if (episodes > 0 && watched >= episodes)
        change.status = Remote::Completed;
    else if (!there || there->status != Remote::Rewatching)
        change.status = Remote::Watching;
    return change;
}

void AnimeSyncController::addStreamed(const StreamedEpisode &episode)
{
    if (!m_account.isSignedIn() || !m_anime.isOnline() || episode.series.isEmpty())
        return;
    m_anime.lookUp(withoutDubNote(episode.series), [this, episode, session = m_session](const QList<AnimeEntry> &entries) {
        if (session == m_session)
            addStreamed(episode, entries);
    });
}

void AnimeSyncController::addStreamed(const StreamedEpisode &episode, const QList<AnimeEntry> &entries)
{
    const QString title = withoutDubNote(episode.series);
    // "Name Season 2" with "S2 E5" is not the second season of that.
    const int season = episode.season > 0 && withoutSeason(title) == title ? episode.season : 1;
    QList<AnimeEntry> parts;
    if (const std::optional<AnimeMatch> match = matchAnime(title, season, episode.last, entries))
        parts = match->parts;
    if (parts.isEmpty()) {
        const QJsonArray chosen = m_settings.value(kStreamedKey).toObject().value(videoTitleKey(title)).toArray();
        if (!chosen.isEmpty()) {
            AnimeEntry entry;
            entry.id = chosen.at(0).toInt();
            entry.title = title;
            entry.episodes = chosen.at(1).toInt();
            parts.append(entry);
        }
    }
    int number = episode.number;
    for (const AnimeEntry &part : std::as_const(parts)) {
        if (number < 1)
            break;
        if (part.episodes == 0 || number <= part.episodes) {
            Streamed &streamed = m_streamed[part.id];
            streamed = {part.title, std::max(streamed.number, number), part.episodes};
            m_sync.start();
            return;
        }
        number -= part.episodes;
    }
    emit notice(tr("This episode of %1 could not be matched, so AniList does not count it.").arg(title));
}

void AnimeSyncController::rememberStreamed(const QString &series, int id, int episodes)
{
    QJsonObject all = m_settings.value(kStreamedKey).toObject();
    all.insert(videoTitleKey(withoutDubNote(series)), QJsonArray{id, episodes});
    m_settings.setValue(kStreamedKey, all);
}

bool AnimeSyncController::saveStreamed()
{
    for (auto streamed = m_streamed.begin(); streamed != m_streamed.end();) {
        const auto remote = m_list->entries.constFind(streamed.key());
        const IAnimeAccount::Entry *there = remote != m_list->entries.cend() ? &*remote : nullptr;
        if (there && (there->status == Remote::Completed || there->progress >= streamed->number)) {
            streamed = m_streamed.erase(streamed); // Watched again.
            continue;
        }
        save(streamed.key(), progressChange(streamed->number, streamed->episodes, there), -1);
        return true;
    }
    return false;
}

void AnimeSyncController::retryLater()
{
    if (!m_streamed.isEmpty())
        QTimer::singleShot(kFailurePauseMs + 1000, this, &AnimeSyncController::sync);
}

void AnimeSyncController::save(int id, const IAnimeAccount::Change &change, int here)
{
    ++m_saving;
    emit changed();
    m_account.save(id, change, [this, id, change, here, session = m_session](const std::optional<IAnimeAccount::Entry> &entry) {
        if (session != m_session)
            return;
        --m_saving;
        if (!entry) {
            m_lastFailure.start();
            retryLater();
            return emit changed();
        }
        m_problem.clear();
        if (m_list)
            m_list->entries.insert(id, *entry);
        if (here >= 0)
            agree(id, {here, entry->progress});
        if (const auto streamed = m_streamed.constFind(id); streamed != m_streamed.cend() && streamed->number <= change.progress.value_or(0)) {
            emit notice(streamed->episodes > 0 ? tr("AniList: %1, %2 of %3 episodes watched").arg(streamed->title).arg(entry->progress).arg(streamed->episodes)
                                               : tr("AniList: %1, %2 episodes watched").arg(streamed->title).arg(entry->progress));
            m_streamed.erase(streamed);
        }
        emit changed();
        emit seasonChanged();
        m_sync.start();
    });
}

void AnimeSyncController::updateSeason()
{
    m_parts.clear();
    m_episodes = 0;
    if (const std::optional<SeriesItem> &opened = m_videos.opened()->current()) {
        if (const std::optional<AnimeMatch> match = m_anime.match(*opened, m_videos.opened()->season())) {
            m_parts = match->parts;
            m_episodes = match->episodes;
        }
    }
    emit seasonChanged();
}

const AnimeEntry *AnimeSyncController::currentPart() const
{
    if (!canTrack())
        return nullptr;
    for (const AnimeEntry &part : m_parts) {
        const auto entry = m_list->entries.constFind(part.id);
        if (entry == m_list->entries.cend() || entry->status != Remote::Completed) {
            // After a finished part, the next one counts once it is started.
            const bool isUntouched = entry == m_list->entries.cend() && &part != &m_parts.constFirst();
            return isUntouched ? &part - 1 : &part;
        }
    }
    return &m_parts.constLast();
}

AnimeSyncController::Status AnimeSyncController::status() const
{
    const AnimeEntry *part = currentPart();
    return part ? statusOf(part->id) : NotListed;
}

AnimeSyncController::Status AnimeSyncController::statusOf(int id) const
{
    if (!m_list || !m_list->entries.contains(id))
        return NotListed;
    return Status(int(m_list->entries.value(id).status) + 1); // The same order.
}

int AnimeSyncController::progressOf(int id) const
{
    return m_list ? m_list->entries.value(id).progress : 0;
}

int AnimeSyncController::progress() const
{
    int sum = 0;
    if (canTrack()) {
        for (const AnimeEntry &part : m_parts)
            sum += m_list->entries.value(part.id).progress;
    }
    return sum;
}

void AnimeSyncController::setStatus(Status status)
{
    if (const AnimeEntry *part = currentPart())
        setStatusOf(part->id, status, part->episodes);
}

void AnimeSyncController::setStatusOf(int id, Status status, int episodes)
{
    if (!m_list || status == NotListed || status == statusOf(id))
        return emit seasonChanged();
    IAnimeAccount::Change change{.status = Remote(int(status) - 1), .progress = {}};
    if (status == Completed && episodes > 0)
        change.progress = episodes;
    save(id, change, -1);
}

} // namespace tempest
