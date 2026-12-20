#include "SeriesController.h"

namespace tempest {

QList<int> SeriesController::seasons() const
{
    QList<int> result;
    if (m_series) {
        for (const VideoItem &video : m_series->episodes) {
            if (!result.contains(video.name.season))
                result.append(video.name.season);
        }
    }
    return result;
}

void SeriesController::setSeason(int season)
{
    if (season == m_season || !seasons().contains(season))
        return;
    m_season = season;
    update();
}

bool SeriesController::seasonWatched() const
{
    return std::ranges::all_of(m_episodes.items(), [](const VideoItem &video) { return video.watched && video.positionMs == 0; });
}

QString SeriesController::nextLabel() const
{
    if (!m_series)
        return {};
    const VideoName &name = m_series->nextEpisode().name;
    return (name.seasonStated ? QStringLiteral("S%1 E%2").arg(name.season) : QStringLiteral("E%1")).arg(name.episodeNumber());
}

void SeriesController::show(const SeriesItem &series)
{
    m_series = series;
    m_season = series.nextEpisode().name.season;
    update();
}

void SeriesController::refresh(const QList<SeriesItem> &all)
{
    if (!m_series)
        return;
    const auto found = std::ranges::find(all, m_series->id, &SeriesItem::id);
    if (found == all.cend())
        return close();
    m_series = *found;
    if (const QList<int> known = seasons(); !known.contains(m_season))
        m_season = known.constFirst();
    update();
}

void SeriesController::close()
{
    if (!m_series)
        return;
    m_series.reset();
    update();
}

void SeriesController::playNext()
{
    if (m_series)
        emit playRequested(m_series->nextEpisode());
}

void SeriesController::setSeasonWatched(bool watched)
{
    QStringList ids;
    for (const VideoItem &video : m_episodes.items())
        ids.append(video.id);
    emit watchedRequested(ids, watched);
}

void SeriesController::update()
{
    QList<VideoItem> episodes;
    if (m_series) {
        episodes = m_series->episodes;
        episodes.removeIf([this](const VideoItem &video) { return video.name.season != m_season; });
    }
    m_episodes.setItems(episodes);
    emit changed();
}

} // namespace tempest
