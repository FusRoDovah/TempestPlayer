#pragma once

#include <QObject>
#include <QString>

namespace tempest {

class PlaybackController;
class StoreRunner;

/// Remembers how far videos were watched. Saves every few seconds, so that
/// little is lost if the computer fails.
class VideoProgressKeeper : public QObject {
    Q_OBJECT

public:
    /// Both must outlive the keeper.
    VideoProgressKeeper(PlaybackController &player, StoreRunner &runner, QObject *parent = nullptr);
    ~VideoProgressKeeper() override;

signals:
    /// A video was paused or left and its position is stored.
    void settled();
    /// A video was played to the end, at most once each time it is opened.
    void finished(const QString &path);

private:
    void follow();
    void save(bool notify);

    PlaybackController &m_player;
    StoreRunner &m_runner;
    QString m_path; ///< The video being followed, or empty.
    qint64 m_positionMs = 0;
    qint64 m_durationMs = 0;
    qint64 m_savedMs = -1;
    bool m_toldFinished = false;
};

} // namespace tempest
