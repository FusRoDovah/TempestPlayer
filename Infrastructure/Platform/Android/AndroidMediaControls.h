#pragma once

#include "Playback/IMediaControls.h"

namespace tempest {

/// Lock screen, notification and headset buttons, through MediaControls.java
/// of the Android app. That also pauses when another app needs the sound, and
/// keeps music playing in the background. There can be only one.
class AndroidMediaControls final : public IMediaControls {
    Q_OBJECT

public:
    explicit AndroidMediaControls(QObject *parent = nullptr);
    ~AndroidMediaControls() override;

    void setItem(const Item &item) override;
    void clear() override;
    void setState(PlaybackState state) override;
    void setTimeline(qint64 positionMs, qint64 durationMs) override;
    void setSpeed(double speed) override;
    void setCanGoNext(bool canGoNext) override;
};

} // namespace tempest
