#pragma once

#include "Playback/AudioTypes.h"
#include "Playback/Chapters.h"

#include <QList>
#include <QObject>
#include <QString>
#include <QUrl>

#include <optional>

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

enum class TrackKind { Audio, Subtitle };

/// One of the audio or subtitle tracks of the current item.
struct MediaTrack {
    TrackKind kind = TrackKind::Audio;
    int id = 0; ///< Counts from 1 for each kind.
    QString title;
    QString language; ///< An ISO 639 code, or empty.
    QString codec;    ///< FFmpeg's name, such as "subrip".
    int channels = 0;
    bool selected = false;
    bool operator==(const MediaTrack &) const = default;
};

/// Evens out loudness using the ReplayGain values stored in the files.
enum class LoudnessMode {
    Off,
    Track, ///< Every track is equally loud.
    Album, ///< Keeps quiet tracks quiet within their album.
};

/// How the picture is shown. Ratios are width by height; 0 means as it is.
struct PictureShape {
    double aspect = 0; ///< Stretches the picture to this ratio.
    double crop = 0;   ///< Cuts the picture to this ratio, for example to lose black bars.
    bool fill = false; ///< Cuts whatever does not fit the window.
    bool operator==(const PictureShape &) const = default;
};

/// How subtitles look that bring no look of their own. Colours are #RRGGBB,
/// opacities go from 0 to 1.
struct SubtitleStyle {
    QString font; ///< A family, or empty for the engine's own.
    double size = 1; ///< Times the normal size.
    bool bold = false;
    QString color = QStringLiteral("#FFFFFF");
    double opacity = 1;
    double outline = 3; ///< Widths are in 720ths of the picture's height.
    QString outlineColor = QStringLiteral("#000000");
    double shadow = 0; ///< Has no effect together with a background.
    QString backgroundColor = QStringLiteral("#000000");
    double backgroundOpacity = 0; ///< 0 shows no box behind the text.
    double raised = 0; ///< From the usual place at the bottom (0) to the top (1).
    bool always = false; ///< Also for subtitles with their own look.
    bool operator==(const SubtitleStyle &) const = default;
};

/// What is known about a stream right now. Zero and empty mean unknown.
struct StreamStats {
    QString videoCodec; ///< FFmpeg's name, such as "hevc".
    int width = 0;
    int height = 0;
    double framesPerSecond = 0;
    QString audioCodec;
    double videoBitsPerSecond = 0;
    double audioBitsPerSecond = 0;
    qint64 downloadBytesPerSecond = 0;
    int bufferPercent = 0; ///< Progress until playback goes on, while buffering.
    qint64 bufferedMs = 0; ///< Loaded ahead of the current position.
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
    /// Names the item to continue with when the current one ends, so that music
    /// plays on without a gap; advanced() reports it. Forgotten after that, and
    /// by load() and stop(). Meant for audio. An engine may ignore an item it
    /// cannot prepare and report finished() instead.
    virtual void setNext(const std::optional<QUrl> &source) = 0;
    virtual void play() = 0;
    virtual void pause() = 0;
    virtual void stop() = 0;

    /// Positions outside the item are clamped. Ignored when nothing is loaded.
    virtual void seek(qint64 positionMs) = 0;

    /// 0.0 is silent and 1.0 is full volume. Other values are clamped.
    virtual void setVolume(double volume) = 0;

    /// 1.0 is normal speed. Values are clamped to 0.25 through 4.0.
    virtual void setSpeed(double speed) = 0;

    /// Changes with tracksChanged(). Empty while nothing is loaded.
    virtual QList<MediaTrack> tracks() const = 0;
    /// An ID of 0 turns the kind off.
    virtual void selectTrack(TrackKind kind, int id) = 0;
    /// Adds a subtitle file to the current item and shows it, or reports
    /// subtitlesRejected().
    virtual void addSubtitles(const QUrl &file) = 0;
    /// Positive values show the track later. They stay until changed.
    virtual void setDelay(TrackKind kind, qint64 delayMs) = 0;

    virtual void setLoudnessMode(LoudnessMode mode) = 0;
    virtual void setEqualizer(const EqualizerGains &gains) = 0;

    /// Empty until the outputs are known; see audioDevicesChanged().
    virtual QList<AudioDevice> audioDevices() const = 0;
    /// Plays through this output, or the system's default if the ID is empty.
    /// The output must be one of audioDevices(), or there may be no sound.
    virtual void setAudioDevice(const QString &id) = 0;

    /// Pauses and shows the next or the previous picture of a video.
    virtual void stepFrame(bool forward) { Q_UNUSED(forward) }
    /// Stays until changed.
    virtual void setPictureShape(const PictureShape &shape) { Q_UNUSED(shape) }
    /// Stays until changed.
    virtual void setSubtitleStyle(const SubtitleStyle &style) { Q_UNUSED(style) }
    /// Writes the current picture to a file, whose suffix says the format.
    /// Answers with screenshotTaken().
    virtual void takeScreenshot(const QString &path, bool withSubtitles)
    {
        Q_UNUSED(withSubtitles)
        emit screenshotTaken(path, false);
    }

    virtual PlaybackState state() const = 0;
    virtual qint64 positionMs() const = 0;
    /// -1 while unknown, for example for a live stream.
    virtual qint64 durationMs() const = 0;
    virtual double volume() const = 0;
    virtual double speed() const = 0;
    /// True while a video track is being shown. Cover art does not count.
    virtual bool hasVideo() const = 0;
    /// Changes with chaptersChanged(). In order, the first starting at 0.
    virtual QList<Chapter> chapters() const { return {}; }
    /// Changes all the time, so it has to be asked for.
    virtual StreamStats streamStats() const { return {}; }

signals:
    void stateChanged(tempest::PlaybackState state);
    void positionChanged(qint64 positionMs);
    void durationChanged(qint64 durationMs);
    void hasVideoChanged(bool hasVideo);
    /// An item from the network said its name. Radio does so for every song.
    void titleChanged(const QString &title);
    void audioDevicesChanged();
    void tracksChanged();
    void chaptersChanged();
    void subtitlesRejected();
    void screenshotTaken(const QString &path, bool saved);
    /// The item ended and the one from setNext() is playing now.
    void advanced();
    /// The item played to its end and nothing follows. Not emitted by stop() or
    /// load().
    void finished();
    void errorOccurred(const tempest::PlaybackError &error);
};

} // namespace tempest
