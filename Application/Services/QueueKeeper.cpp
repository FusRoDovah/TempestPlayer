#include "QueueKeeper.h"

#include "Controllers/PlaybackController.h"
#include "Services/StoreRunner.h"

#include <chrono>

using namespace std::chrono_literals;

namespace tempest {
namespace {

const QString kIndexKey = QStringLiteral("playback.queueIndex");

} // namespace

QueueKeeper::QueueKeeper(PlaybackController &player, StoreRunner &runner, ISettingsStore &settings, QObject *parent)
    : QObject(parent), m_player(player), m_runner(runner), m_settings(settings)
{
    m_saveDelay.setSingleShot(true);
    m_saveDelay.setInterval(500ms);
    connect(&m_saveDelay, &QTimer::timeout, this, &QueueKeeper::save);
    PlayQueue *queue = player.queue();
    connect(queue, &PlayQueue::contentChanged, &m_saveDelay, qOverload<>(&QTimer::start));
    connect(queue, &PlayQueue::currentIndexChanged, this, [this, queue] {
        m_settings.setValue(kIndexKey, queue->currentIndex());
    });

    // The track is looked up by ID: rows shift if files went missing.
    runner.query(
        this,
        [index = settings.value(kIndexKey, 0).toInt()](IStore &store) {
            const QStringList ids = store.user().queue();
            return std::pair(store.user().tracksById(ids), ids.value(index));
        },
        [this](const std::pair<QList<TrackItem>, QString> &saved) {
            const auto &[tracks, currentId] = saved;
            const auto current = std::ranges::find(tracks, currentId, &TrackItem::id);
            m_player.restoreQueue(tracks, current == tracks.cend() ? 0 : static_cast<int>(current - tracks.cbegin()));
        });
}

QueueKeeper::~QueueKeeper()
{
    if (m_saveDelay.isActive())
        save();
}

void QueueKeeper::refresh()
{
    m_runner.query(
        this, [ids = m_player.queue()->trackIds()](IStore &store) { return store.user().tracksById(ids); },
        [this](const QList<TrackItem> &tracks) { m_player.updateDetails(tracks); });
}

void QueueKeeper::save()
{
    // Only library tracks have an ID; Spotify's are not kept.
    QStringList ids = m_player.queue()->trackIds();
    ids.removeAll(QString());
    m_runner.write([ids](IStore &store) { store.user().saveQueue(ids); });
}

} // namespace tempest
