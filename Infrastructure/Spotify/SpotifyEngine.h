#pragma once

#include "Playback/IPlaybackEngine.h"

#include <QElapsedTimer>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>

namespace tempest {

class SpotifyApi;

/// Plays "spotify:track:..." addresses by remote-controlling one of the user's
/// Spotify apps through Spotify Connect. The sound never passes through this
/// application. Follows the app by asking it every second while playing.
class SpotifyEngine : public IPlaybackEngine {
    Q_OBJECT

public:
    /// The API must outlive the engine.
    explicit SpotifyEngine(SpotifyApi &api, QObject *parent = nullptr);

    static bool handles(const QUrl &source) { return source.scheme() == u"spotify"; }

    /// Plays on this device from now on; empty for the active or first one.
    void setDevice(const QString &deviceId) { m_deviceId = deviceId; }

    void load(const QUrl &source, const LoadOptions &options = {}) override;
    void setNext(const std::optional<QUrl> &) override {}
    void play() override;
    void pause() override;
    void stop() override;
    void seek(qint64 positionMs) override;
    void setVolume(double volume) override;
    void setSpeed(double) override {}
    QList<MediaTrack> tracks() const override { return {}; }
    void selectTrack(TrackKind, int) override {}
    void addSubtitles(const QUrl &) override { emit subtitlesRejected(); }
    void setDelay(TrackKind, qint64) override {}
    void setLoudnessMode(LoudnessMode) override {}
    void setEqualizer(const EqualizerGains &) override {}
    QList<AudioDevice> audioDevices() const override { return {}; }
    void setAudioDevice(const QString &) override {}

    PlaybackState state() const override { return m_state; }
    qint64 positionMs() const override;
    qint64 durationMs() const override { return m_durationMs; }
    double volume() const override { return m_volume; }
    double speed() const override { return 1.0; }
    bool hasVideo() const override { return false; }

private:
    void start(const QString &deviceId, qint64 startMs);
    void poll();
    void follow(const QJsonObject &player);
    void command(const QByteArray &verb, const QString &path, const QJsonDocument &body = {});
    void fail(PlaybackErrorKind kind, const QString &message);

    void setState(PlaybackState state);
    void setPosition(qint64 positionMs);
    void setDuration(qint64 durationMs);

    SpotifyApi &m_api;
    QString m_deviceId;
    QString m_playingDevice;
    QString m_uri;
    int m_loadId = 0;
    bool m_engaged = false; ///< Spotify plays what this engine asked for.
    QElapsedTimer m_sinceLoad;
    QElapsedTimer m_sinceFinish; ///< Spotify may go on by itself after our song.
    QTimer m_poll;
    QTimer m_tick;
    QTimer m_volumeLater;

    PlaybackState m_state = PlaybackState::Stopped;
    qint64 m_reportedMs = 0;  ///< Position from Spotify's last answer...
    QElapsedTimer m_sinceReport; ///< ...and the time since then, while playing.
    qint64 m_positionMs = 0; ///< Last position announced.
    qint64 m_durationMs = -1;
    double m_volume = 1.0;
};

} // namespace tempest
