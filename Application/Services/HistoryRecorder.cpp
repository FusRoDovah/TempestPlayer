#include "HistoryRecorder.h"

#include "Controllers/PlaybackController.h"
#include "Models/EntityId.h"
#include "Playback/YouTubeLink.h"
#include "Services/StoreRunner.h"

#include <QDateTime>

#include <algorithm>

namespace tempest {
namespace {

constexpr qint64 kShortestPlayMs = 5'000;
constexpr qint64 kSaveEveryMs = 10'000; // At most this much is lost in a crash.
constexpr double kCompletedAt = 0.9;

} // namespace

HistoryRecorder::HistoryRecorder(PlaybackController &player, StoreRunner &runner, QObject *parent)
    : QObject(parent), m_player(player), m_runner(runner)
{
    connect(&player, &PlaybackController::mediaChanged, this, &HistoryRecorder::begin);
    connect(&player, &PlaybackController::positionChanged, this, [this] { follow(m_player.position()); });
    connect(&player, &PlaybackController::finished, this, &HistoryRecorder::save);
    connect(&player, &PlaybackController::titleChanged, this, [this] {
        // Late news about the same item. Radio also announces every new song.
        if (m_item.playedMs > 0 && m_item.playedMs < kShortestPlayMs)
            m_item.title = m_player.title();
    });
}

HistoryRecorder::~HistoryRecorder()
{
    save();
}

void HistoryRecorder::begin()
{
    save();
    m_item = {};
    m_savedPlayedMs = 0;
}

void HistoryRecorder::follow(qint64 positionMs)
{
    // Spotify keeps its own history; its plays are not counted here.
    if (positionMs <= 0 || m_player.source().scheme() == u"spotify")
        return; // Also reported when playback stops; keep where that was.
    constexpr qint64 longestStepMs = 3'000; // Anything longer was a jump.
    const qint64 step = positionMs - m_item.endPositionMs;
    m_item.endPositionMs = positionMs;
    if (step <= 0 || step > longestStepMs)
        return;
    if (m_item.playedMs == 0) {
        m_item.id = EntityId::create().toString();
        m_item.startedAtMs = QDateTime::currentMSecsSinceEpoch();
        m_item.trackId = m_player.trackId();
        m_item.title = m_player.title();
        m_item.subtitle = m_player.artist();
        // Network addresses can contain access tokens, so they are not kept.
        // YouTube's plain ones are harmless.
        const std::optional<YouTubeLink> youTube = YouTubeLink::parse(m_player.source());
        m_item.path = youTube ? youTube->address().toString() : m_player.source().toLocalFile();
    }
    m_item.playedMs += step;
    m_item.durationMs = std::max<qint64>(m_player.duration(), m_item.durationMs);
    if (m_player.hasVideo())
        m_item.kind = MediaKind::Video;
    if (m_item.playedMs - m_savedPlayedMs >= kSaveEveryMs)
        save();
}

void HistoryRecorder::save()
{
    // An item shorter than the minimum counts if it was played to its end.
    const bool completed = m_item.durationMs > 0 && m_item.endPositionMs >= m_item.durationMs * kCompletedAt;
    if (m_item.playedMs == m_savedPlayedMs || (m_item.playedMs < kShortestPlayMs && !completed))
        return;
    m_item.completed = m_item.completed || completed;
    m_savedPlayedMs = m_item.playedMs;
    m_runner.write(
        this,
        [item = m_item](IStore &store) {
            store.user().saveHistory(item);
            return true;
        },
        [this](bool) { emit recorded(); });
}

} // namespace tempest
