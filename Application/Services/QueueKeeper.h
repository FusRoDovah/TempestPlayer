#pragma once

#include <QObject>
#include <QTimer>

namespace tempest {

class ISettingsStore;
class PlaybackController;
class StoreRunner;

/// Brings the play queue back after a restart.
class QueueKeeper : public QObject {
public:
    /// Restores the queue, then saves every change. All must outlive this.
    QueueKeeper(PlaybackController &player, StoreRunner &runner, ISettingsStore &settings, QObject *parent = nullptr);
    ~QueueKeeper() override;

    /// Shows new details of the tracks, such as edited tags.
    void refresh();

private:
    void save();

    PlaybackController &m_player;
    StoreRunner &m_runner;
    ISettingsStore &m_settings;
    QTimer m_saveDelay;
};

} // namespace tempest
