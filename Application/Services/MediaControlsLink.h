#pragma once

#include "Playback/IMediaControls.h"

#include <QElapsedTimer>
#include <QObject>

#include <functional>

namespace tempest {

class PlaybackController;

/// Keeps the system's media controls and the player in step.
class MediaControlsLink : public QObject {
    Q_OBJECT

public:
    using ArtworkPath = std::function<QString(const QString &artworkKey)>;

    /// The player and the controls must outlive this object.
    MediaControlsLink(PlaybackController &player, IMediaControls &controls, ArtworkPath artworkPath,
                      QObject *parent = nullptr);

private:
    void showItem();
    void showTimeline();
    void followPosition();

    PlaybackController &m_player;
    IMediaControls &m_controls;
    ArtworkPath m_artworkPath;
    qint64 m_shownPositionMs = 0;
    QElapsedTimer m_sinceShown;
};

} // namespace tempest
