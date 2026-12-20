#pragma once

#include "Playback/IPlaybackEngine.h"

#include <functional>

namespace tempest {

/// Makes two engines look like one: a special engine plays what it is meant
/// for, and the main engine everything else. Only one of them plays at a time.
class PlaybackSwitch : public IPlaybackEngine {
    Q_OBJECT

public:
    using IsSpecial = std::function<bool(const QUrl &source)>;

    /// The engines must outlive the switch.
    PlaybackSwitch(IPlaybackEngine &main, IPlaybackEngine &special, IsSpecial isSpecial, QObject *parent = nullptr);

    void load(const QUrl &source, const LoadOptions &options = {}) override;
    void setNext(const std::optional<QUrl> &source) override;
    void play() override { m_active->play(); }
    void pause() override { m_active->pause(); }
    void stop() override { m_active->stop(); }
    void seek(qint64 positionMs) override { m_active->seek(positionMs); }
    void setVolume(double volume) override;
    void setSpeed(double speed) override;
    QList<MediaTrack> tracks() const override { return m_active->tracks(); }
    void selectTrack(TrackKind kind, int id) override { m_active->selectTrack(kind, id); }
    void addSubtitles(const QUrl &file) override { m_active->addSubtitles(file); }
    void setDelay(TrackKind kind, qint64 delayMs) override { m_main.setDelay(kind, delayMs); }
    void setLoudnessMode(LoudnessMode mode) override { m_main.setLoudnessMode(mode); }
    void setEqualizer(const EqualizerGains &gains) override { m_main.setEqualizer(gains); }
    QList<AudioDevice> audioDevices() const override { return m_main.audioDevices(); }
    void setAudioDevice(const QString &id) override { m_main.setAudioDevice(id); }

    void stepFrame(bool forward) override { m_active->stepFrame(forward); }
    void setPictureShape(const PictureShape &shape) override { m_main.setPictureShape(shape); }
    void takeScreenshot(const QString &path, bool withSubtitles) override { m_active->takeScreenshot(path, withSubtitles); }

    PlaybackState state() const override { return m_active->state(); }
    qint64 positionMs() const override { return m_active->positionMs(); }
    qint64 durationMs() const override { return m_active->durationMs(); }
    double volume() const override { return m_active->volume(); }
    double speed() const override { return m_active->speed(); }
    bool hasVideo() const override { return m_active->hasVideo(); }
    StreamStats streamStats() const override { return m_active->streamStats(); }
    QList<Chapter> chapters() const override { return m_active->chapters(); }

private:
    void forward(IPlaybackEngine &engine);

    IPlaybackEngine &m_main;
    IPlaybackEngine &m_special;
    IsSpecial m_isSpecial;
    IPlaybackEngine *m_active;
};

} // namespace tempest
