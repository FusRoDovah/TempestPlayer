#pragma once

#include "Playback/IPlaybackEngine.h"

namespace tempest {

/// Playback engine without audio or video. Any existing file "plays" for ten
/// seconds, and time only passes when a test calls advance().
class FakePlaybackEngine final : public IPlaybackEngine {
    Q_OBJECT

public:
    static constexpr qint64 kDurationMs = 10'000;

    using IPlaybackEngine::IPlaybackEngine;

    void load(const QUrl &source, const LoadOptions &options = {}) override;
    void setNext(const std::optional<QUrl> &source) override { m_next = source; }
    void play() override;
    void pause() override;
    void stop() override;
    void seek(qint64 positionMs) override;
    void setVolume(double volume) override;
    void setSpeed(double speed) override;
    void setLoudnessMode(LoudnessMode mode) override { m_loudnessMode = mode; }

    PlaybackState state() const override { return m_state; }
    qint64 positionMs() const override { return m_positionMs; }
    qint64 durationMs() const override { return m_durationMs; }
    double volume() const override { return m_volume; }
    double speed() const override { return m_speed; }
    bool hasVideo() const override { return m_hasVideo; }

    void advance(qint64 realTimeMs);
    std::optional<QUrl> next() const { return m_next; }
    LoudnessMode loudnessMode() const { return m_loudnessMode; }
    void setHasVideo(bool hasVideo);

private:
    bool isLoaded() const;
    void setState(PlaybackState state);
    void setPosition(qint64 positionMs);
    void setDuration(qint64 durationMs);

    PlaybackState m_state = PlaybackState::Stopped;
    qint64 m_positionMs = 0;
    qint64 m_durationMs = -1;
    double m_volume = 1.0;
    double m_speed = 1.0;
    bool m_hasVideo = false;
    int m_loadId = 0;
    std::optional<QUrl> m_next;
    LoudnessMode m_loudnessMode = LoudnessMode::Off;
};

} // namespace tempest
