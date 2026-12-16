#pragma once

#include "Playback/IPlaybackEngine.h"

#include <QObject>
#include <QString>

namespace tempest {

/// The system's own playback controls: media keys, headset buttons and the
/// panel next to the volume slider. Shows what plays and reports key presses.
class IMediaControls : public QObject {
    Q_OBJECT

public:
    struct Item {
        QString title;
        QString artist;
        QString album;
        QString artworkPath; ///< A picture file, or empty.
        bool isVideo = false;
        bool operator==(const Item &) const = default;
    };

    using QObject::QObject;

    virtual void setItem(const Item &item) = 0;
    /// Removes the player from the system's controls.
    virtual void clear() = 0;
    virtual void setState(PlaybackState state) = 0;
    /// A negative duration means unknown.
    virtual void setTimeline(qint64 positionMs, qint64 durationMs) = 0;
    virtual void setSpeed(double speed) = 0;
    virtual void setCanGoNext(bool canGoNext) = 0;

signals:
    void playRequested();
    void pauseRequested();
    void stopRequested();
    void nextRequested();
    void previousRequested();
    void seekRequested(qint64 positionMs);
};

} // namespace tempest
