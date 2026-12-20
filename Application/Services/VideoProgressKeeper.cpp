#include "VideoProgressKeeper.h"

#include "Controllers/PlaybackController.h"
#include "Services/StoreRunner.h"

namespace tempest {
namespace {

constexpr qint64 kSaveEveryMs = 5'000;
constexpr qint64 kShortestMs = 10'000; // Stopping before this is not worth remembering.
constexpr double kFinishedAt = 0.9;    // The rest is mostly credits.

} // namespace

VideoProgressKeeper::VideoProgressKeeper(PlaybackController &player, StoreRunner &runner, QObject *parent)
    : QObject(parent), m_player(player), m_runner(runner)
{
    connect(&player, &PlaybackController::positionChanged, this, &VideoProgressKeeper::follow);
    connect(&player, &PlaybackController::stateChanged, this, [this] {
        if (!m_player.isPlaying())
            save(true);
    });
    connect(&player, &PlaybackController::mediaChanged, this, [this] {
        save(true);
        m_path.clear();
    });
}

VideoProgressKeeper::~VideoProgressKeeper()
{
    save(false);
}

void VideoProgressKeeper::follow()
{
    // Zero is also reported when playback stops; keep where that was.
    if (!m_player.hasVideo() || !m_player.source().isLocalFile() || m_player.position() <= 0)
        return;
    if (m_path.isEmpty()) {
        m_path = m_player.source().toLocalFile();
        m_savedMs = -1;
        m_toldFinished = false;
    }
    m_positionMs = m_player.position();
    m_durationMs = m_player.duration();
    if (!m_toldFinished && m_durationMs > 0 && double(m_positionMs) >= double(m_durationMs) * kFinishedAt) {
        m_toldFinished = true;
        emit finished(m_path);
    }
    if (qAbs(m_positionMs - m_savedMs) >= kSaveEveryMs)
        save(false);
}

void VideoProgressKeeper::save(bool notify)
{
    if (m_path.isEmpty())
        return;
    m_savedMs = m_positionMs;
    const bool finished = m_durationMs > 0 && double(m_positionMs) >= double(m_durationMs) * kFinishedAt;
    m_runner.write(
        this,
        [path = m_path, position = m_positionMs < kShortestMs ? 0 : m_positionMs, finished](IStore &store) {
            store.user().saveVideoPosition(path, position, finished);
            return true;
        },
        [this, notify](bool) {
            if (notify)
                emit settled();
        });
}

} // namespace tempest
