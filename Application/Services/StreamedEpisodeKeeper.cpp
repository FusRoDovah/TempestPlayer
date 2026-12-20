#include "StreamedEpisodeKeeper.h"

#include "Controllers/PlaybackController.h"

#include <utility>

namespace tempest {
namespace {

constexpr double kFinishedAt = 0.9;     // The rest is mostly credits.
constexpr qint64 kShortestMs = 60'000; // A stream can start with a wrong duration.

} // namespace

StreamedEpisodeKeeper::StreamedEpisodeKeeper(PlaybackController &player, QObject *parent) : QObject(parent), m_player(player)
{
    connect(&player, &PlaybackController::positionChanged, this, &StreamedEpisodeKeeper::follow);
}

void StreamedEpisodeKeeper::follow()
{
    if (m_stream.source.isEmpty() || m_player.source() != m_stream.source || !m_player.hasVideo())
        return;
    const qint64 duration = m_player.duration();
    if (duration >= kShortestMs && double(m_player.position()) >= double(duration) * kFinishedAt)
        emit watched(std::exchange(m_stream, {}).episode);
}

} // namespace tempest
