#pragma once

#include "MpvHandle.h"
#include "Playback/IPlaybackEngine.h"

namespace tempest {

class MpvPlaybackEngine final : public IPlaybackEngine {
    Q_OBJECT

public:
    explicit MpvPlaybackEngine(MpvHandle mpv, QObject *parent = nullptr);
    ~MpvPlaybackEngine() override;

    void load(const QUrl &source, const LoadOptions &options = {}) override;
    void setNext(const std::optional<QUrl> &source) override;
    void play() override;
    void pause() override;
    void stop() override;
    void seek(qint64 positionMs) override;
    void setVolume(double volume) override;
    void setSpeed(double speed) override;
    void setLoudnessMode(LoudnessMode mode) override;

    PlaybackState state() const override { return m_state; }
    qint64 positionMs() const override { return m_positionMs; }
    qint64 durationMs() const override { return m_durationMs; }
    double volume() const override { return m_volume; }
    double speed() const override { return m_speed; }
    bool hasVideo() const override { return m_hasVideo; }

private:
    void processEvents();
    void handleFileLoaded();
    void handlePropertyChange(const mpv_event &event);
    void handleLoadReply(const mpv_event &event);
    void advance();
    void handleEndOfFile(const mpv_event_end_file &end);
    void fail(PlaybackErrorKind kind, const QString &message);
    void unload(PlaybackState state);
    void updateLoadedState();

    void command(const QList<QByteArray> &arguments, quint64 replyId = 0);
    void requestProperty(quint64 id, const char *name, mpv_format format);
    void setFlag(const char *property, bool value);

    void setState(PlaybackState state);
    void setPosition(qint64 positionMs);
    void setDuration(qint64 durationMs);
    void setHasVideo(bool hasVideo);

    MpvHandle m_mpv;
    PlaybackState m_state = PlaybackState::Stopped;
    qint64 m_positionMs = 0;
    qint64 m_durationMs = -1;
    double m_volume = 1.0;
    double m_speed = 1.0;
    bool m_hasVideo = false;

    // mpv works asynchronously, so events about an earlier file can still
    // arrive after load() or stop(). These identify the file that counts.
    quint64 m_loadId = 0;
    qint64 m_expectedEntry = -1;
    qint64 m_startedEntry = -1;
    quint64 m_nextId = 0;
    qint64 m_nextEntry = -1; ///< Waiting in mpv's playlist, or -1.
    bool m_loaded = false;
    bool m_isLocal = true;

    bool m_paused = false;
    bool m_buffering = false;
    bool m_seeking = false;
};

} // namespace tempest
