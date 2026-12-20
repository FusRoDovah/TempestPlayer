#include "EpisodePresence.h"

#include "Anime/EpisodeLabel.h"
#include "Controllers/PlaybackController.h"
#include "Controllers/PresenceController.h"
#include "Controllers/VideoController.h"

namespace tempest {
namespace {

QString episodeText(int season, const QString &number, int episodes)
{
    const QString text = episodes > 0 ? EpisodePresence::tr("Episode %1 of %2").arg(number).arg(episodes)
                                      : EpisodePresence::tr("Episode %1").arg(number);
    return season > 1 ? EpisodePresence::tr("Season %1 · %2").arg(season).arg(text)
         : season == 0 ? EpisodePresence::tr("Special %1").arg(number) : text;
}

QString publicAddress(const AnimeEntry &entry)
{
    return entry.coverAddress.startsWith(u"https://") ? entry.coverAddress : QString();
}

} // namespace

EpisodePresence::EpisodePresence(PlaybackController &player, VideoController &videos, AnimeController &anime,
                                 PresenceController &presence, QObject *parent)
    : QObject(parent), m_player(player), m_videos(videos), m_anime(anime), m_presence(presence)
{
    connect(&player, &PlaybackController::mediaChanged, this, &EpisodePresence::update);
    // Comes after every change in the library and of the titles.
    connect(&anime, &AnimeController::detailsChanged, this, &EpisodePresence::update);
}

void EpisodePresence::expect(const StreamRequest &stream)
{
    m_stream = stream;
    m_found.reset();
    if (stream.episode.series.isEmpty())
        return;
    m_anime.identify(stream.episode, [this, source = stream.source](const std::optional<AnimeController::Identified> &found) {
        if (source != m_stream.source)
            return; // Something else plays by now.
        m_found = found;
        update();
    });
}

void EpisodePresence::update()
{
    const QUrl source = m_player.source();
    std::optional<PresenceController::Episode> result;
    if (const StreamedEpisode &episode = m_stream.episode; !m_stream.source.isEmpty() && source == m_stream.source) {
        if (episode.number > 0 && episode.last > 0) {
            const QString title = m_found ? m_anime.titleOf(m_found->entry) : QString();
            if (!title.isEmpty()) // Names the season and part that is meant.
                result = {.series = title, .text = episodeText(1, QString::number(m_found->number), m_found->entry.episodes), .imageUrl = {}};
            else
                result = {.series = withoutDubNote(episode.series),
                          .text = episodeText(std::max(1, episode.season), QString::number(episode.number), m_found ? m_found->seasonEpisodes : 0),
                          .imageUrl = {}};
            if (m_found)
                result->imageUrl = publicAddress(m_found->entry);
        }
    } else if (source.isLocalFile()) {
        const QString path = source.toLocalFile();
        for (const SeriesItem &series : m_videos.allSeries()) {
            const auto video = std::ranges::find(series.episodes, path, &VideoItem::path);
            if (video == series.episodes.cend())
                continue;
            const int season = video->name.season;
            const std::optional<AnimeMatch> anime = m_anime.match(series, season);
            result = {.series = series.title,
                      .text = episodeText(season, video->name.episodeNumber(), anime && anime->ofSeason ? anime->episodes : 0),
                      .imageUrl = anime ? publicAddress(anime->entry) : QString()};
            break;
        }
    }
    m_presence.setEpisode(result);
}

} // namespace tempest
