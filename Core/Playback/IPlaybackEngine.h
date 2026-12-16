#pragma once

#include <QObject>
#include <QString>
#include <QUrl>

namespace tempest {

enum class PlaybackState {
    Stopped, ///< Nothing loaded, or playback ended.
    Loading,
    Playing,
    Paused,
    Buffering,
    Failed, ///< Loading or decoding failed; see errorOccurred().
};

enum class PlaybackErrorKind {
    NotFound,
    AccessDenied,
    UnsupportedFormat,
    Network,
    Internal,
};

struct PlaybackError {
    PlaybackErrorKind kind = PlaybackErrorKind::Internal;
    QString message;
};

struct LoadOptions {
    qint64 startMs = 0;
    bool startPaused = false;
};

/// Plays one media item at a time. Backends implement this interface; nothing
/// outside a backend may rely on backend-specific behaviour.
///
/// Calls return immediately and results arrive through signals. All methods
/// and signals belong to the thread the engine lives in.
class IPlaybackEngine : public QObject {
    Q_OBJECT

public:
    explicit IPlaybackEngine(QObject *parent = nullptr);
    ~IPlaybackEngine() override;

    /// Replaces the current item and starts it unless startPaused is set.
    virtual void load(const QUrl &source, const LoadOptions &options = {}) = 0;
    virtual void play() = 0;
    virtual void pause() = 0;
    virtual void stop() = 0;

    /// Positions outside the item are clamped. Ignored when nothing is loaded.
    virtual void seek(qint64 positionMs) = 0;

    /// 0.0 is silent and 1.0 is full volume. Other values are clamped.
    virtual void setVolume(double volume) = 0;

    /// 1.0 is normal speed. Values are clamped to 0.25 through 4.0.
    virtual void setSpeed(double speed) = 0;

    virtual PlaybackState state() const = 0;
    virtual qint64 positionMs() const = 0;
    /// -1 while unknown, for example for a live stream.
    virtual qint64 durationMs() const = 0;
    virtual double volume() const = 0;
    virtual double speed() const = 0;
    /// True while a video track is being shown. Cover art does not count.
    virtual bool hasVideo() const = 0;

signals:
    void stateChanged(tempest::PlaybackState state);
    void positionChanged(qint64 positionMs);
    void durationChanged(qint64 durationMs);
    void hasVideoChanged(bool hasVideo);
    /// The item played to its end. Not emitted by stop() or load().
    void finished();
    void errorOccurred(const tempest::PlaybackError &error);
};

} // namespace tempest
