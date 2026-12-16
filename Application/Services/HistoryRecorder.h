#pragma once

#include "Library/UserTypes.h"

#include <QObject>

namespace tempest {

class PlaybackController;
class StoreRunner;

/// Notes what was played, from where to where. Skipped items are left out.
class HistoryRecorder : public QObject {
    Q_OBJECT

public:
    /// Both must outlive the recorder.
    HistoryRecorder(PlaybackController &player, StoreRunner &runner, QObject *parent = nullptr);
    ~HistoryRecorder() override;

signals:
    void recorded();

private:
    void begin();
    void follow(qint64 positionMs);
    void save();

    PlaybackController &m_player;
    StoreRunner &m_runner;
    HistoryItem m_item;
    qint64 m_savedPlayedMs = 0;
};

} // namespace tempest
