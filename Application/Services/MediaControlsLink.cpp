#include "MediaControlsLink.h"

#include "Controllers/PlaybackController.h"

namespace tempest {

MediaControlsLink::MediaControlsLink(PlaybackController &player, IMediaControls &controls, ArtworkPath artworkPath,
                                     QObject *parent)
    : QObject(parent), m_player(player), m_controls(controls), m_artworkPath(std::move(artworkPath))
{
    connect(&player, &PlaybackController::mediaChanged, this, &MediaControlsLink::showItem);
    connect(&player, &PlaybackController::titleChanged, this, &MediaControlsLink::showItem);
    connect(&player, &PlaybackController::hasVideoChanged, this, &MediaControlsLink::showItem);
    connect(&player, &PlaybackController::stateChanged, this, [this] {
        m_controls.setState(m_player.state());
        showTimeline();
    });
    connect(&player, &PlaybackController::durationChanged, this, &MediaControlsLink::showTimeline);
    connect(&player, &PlaybackController::positionChanged, this, &MediaControlsLink::followPosition);
    connect(&player, &PlaybackController::speedChanged, this, [this] {
        m_controls.setSpeed(m_player.speed());
        showTimeline();
    });
    connect(&player, &PlaybackController::hasNextChanged, this, [this] { m_controls.setCanGoNext(m_player.hasNext()); });

    // Toggling would do the opposite if the system's idea of the state is old.
    connect(&controls, &IMediaControls::playRequested, this, [this] {
        if (!m_player.isPlaying())
            m_player.togglePlay();
    });
    connect(&controls, &IMediaControls::pauseRequested, this, [this] {
        if (m_player.isPlaying())
            m_player.togglePlay();
    });
    connect(&controls, &IMediaControls::stopRequested, &player, &PlaybackController::stop);
    connect(&controls, &IMediaControls::nextRequested, &player, &PlaybackController::next);
    connect(&controls, &IMediaControls::previousRequested, &player, &PlaybackController::previous);
    connect(&controls, &IMediaControls::seekRequested, &player, &PlaybackController::seek);

    m_controls.setSpeed(player.speed());
    m_controls.setCanGoNext(player.hasNext());
    showItem();
    m_controls.setState(player.state());
}

void MediaControlsLink::showItem()
{
    if (!m_player.hasMedia())
        return m_controls.clear();
    m_controls.setItem({
        .title = m_player.title(),
        .artist = m_player.artist(),
        .album = m_player.album(),
        .artworkPath = m_player.artworkKey().isEmpty() || m_player.artworkKey().startsWith(u"https://") ? QString() : m_artworkPath(m_player.artworkKey()),
        .isVideo = m_player.hasVideo(),
    });
}

void MediaControlsLink::showTimeline()
{
    m_shownPositionMs = m_player.position();
    m_sinceShown.start();
    m_controls.setTimeline(m_shownPositionMs, m_player.duration());
}

/// The system counts on by itself, so it only needs to hear about jumps and,
/// now and then, the exact position.
void MediaControlsLink::followPosition()
{
    constexpr qint64 refreshMs = 5'000;
    constexpr qint64 toleranceMs = 1'000;
    const qint64 elapsedMs = m_sinceShown.isValid() ? m_sinceShown.elapsed() : refreshMs;
    const qint64 expectedMs = m_shownPositionMs + qRound64(double(elapsedMs) * m_player.speed());
    if (elapsedMs >= refreshMs || qAbs(m_player.position() - expectedMs) > toleranceMs)
        showTimeline();
}

} // namespace tempest
