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
    QList<MediaTrack> tracks() const override { return m_tracks; }
    void selectTrack(TrackKind kind, int id) override;
    void addSubtitles(const QUrl &file) override;
    void setDelay(TrackKind kind, qint64 delayMs) override { m_delays[int(kind)] = delayMs; }
    void setLoudnessMode(LoudnessMode mode) override { m_loudnessMode = mode; }
    void setEqualizer(const EqualizerGains &gains) override { m_equalizer = gains; }
    QList<AudioDevice> audioDevices() const override { return m_audioDevices; }
    void setAudioDevice(const QString &id) override { m_audioDevice = id; }

    void stepFrame(bool forward) override { m_steps += forward ? 1 : -1; }
    void setPictureShape(const PictureShape &shape) override { m_shape = shape; }
    void setSubtitleStyle(const SubtitleStyle &style) override { m_subtitleStyle = style; }
    int steps() const { return m_steps; }
    PictureShape pictureShape() const { return m_shape; }
    SubtitleStyle subtitleStyle() const { return m_subtitleStyle; }

    PlaybackState state() const override { return m_state; }
    qint64 positionMs() const override { return m_positionMs; }
    qint64 durationMs() const override { return m_durationMs; }
    double volume() const override { return m_volume; }
    double speed() const override { return m_speed; }
    bool hasVideo() const override { return m_hasVideo; }

    void advance(qint64 realTimeMs);
    std::optional<QUrl> next() const { return m_next; }
    LoudnessMode loudnessMode() const { return m_loudnessMode; }
    EqualizerGains equalizer() const { return m_equalizer; }
    QString audioDevice() const { return m_audioDevice; }
    qint64 delayMs(TrackKind kind) const { return m_delays[int(kind)]; }
    void setTracks(const QList<MediaTrack> &tracks);
    QList<Chapter> chapters() const override { return m_chapters; }
    void setChapters(const QList<Chapter> &chapters)
    {
        m_chapters = chapters;
        emit chaptersChanged();
    }
    /// Plugs outputs in or out.
    void setAudioDevices(const QList<AudioDevice> &devices)
    {
        m_audioDevices = devices;
        emit audioDevicesChanged();
    }
    void setHasVideo(bool hasVideo);
    /// For every file loaded from now on.
    void setFileDuration(qint64 durationMs) { m_fileDurationMs = durationMs; }

private:
    bool isLoaded() const;
    void setState(PlaybackState state);
    void setPosition(qint64 positionMs);
    void setDuration(qint64 durationMs);

    PlaybackState m_state = PlaybackState::Stopped;
    qint64 m_positionMs = 0;
    qint64 m_durationMs = -1;
    qint64 m_fileDurationMs = kDurationMs;
    QList<Chapter> m_chapters;
    double m_volume = 1.0;
    double m_speed = 1.0;
    bool m_hasVideo = false;
    int m_loadId = 0;
    std::optional<QUrl> m_next;
    LoudnessMode m_loudnessMode = LoudnessMode::Off;
    EqualizerGains m_equalizer{};
    QList<AudioDevice> m_audioDevices;
    QString m_audioDevice;
    QList<MediaTrack> m_tracks;
    std::array<qint64, 2> m_delays{};
    int m_steps = 0;
    PictureShape m_shape;
    SubtitleStyle m_subtitleStyle;
};

} // namespace tempest
