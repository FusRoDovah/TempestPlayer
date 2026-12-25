#pragma once

#include "MpvHandle.h"
#include "Playback/IPlaybackEngine.h"
#include "Playback/StreamRequest.h"

#include <QHash>

namespace tempest {

class MpvPlaybackEngine final : public IPlaybackEngine {
    Q_OBJECT

public:
    explicit MpvPlaybackEngine(MpvHandle mpv, QObject *parent = nullptr);
    ~MpvPlaybackEngine() override;

    /// Says what loading this address needs besides it. Replaces the last one.
    void prepare(const StreamRequest &stream) { m_prepared = stream; }
    /// The sound track to start with, if a video has several: the first of
    /// these languages that there is, by codes such as "eng".
    void setAudioLanguages(const QStringList &codes) { setText("alang", codes.join(u',').toUtf8()); }
    /// For systems where mpv finds no fonts by itself: a folder with only
    /// fonts for subtitles.
    void setSubtitleFonts(const QString &folder) { setText("sub-fonts-dir", folder.toUtf8()); }
    void load(const QUrl &source, const LoadOptions &options = {}) override;
    void setNext(const std::optional<QUrl> &source) override;
    void play() override;
    void pause() override;
    void stop() override;
    void seek(qint64 positionMs) override;
    void setVolume(double volume) override;
    void setSpeed(double speed) override;
    QList<MediaTrack> tracks() const override { return m_tracks; }
    void selectTrack(TrackKind kind, int id) override;
    void addSubtitles(const QUrl &file) override;
    void setDelay(TrackKind kind, qint64 delayMs) override;
    void setLoudnessMode(LoudnessMode mode) override;
    void setEqualizer(const EqualizerGains &gains) override;
    QList<AudioDevice> audioDevices() const override { return m_audioDevices; }
    void setAudioDevice(const QString &id) override;

    void stepFrame(bool forward) override;
    void setPictureShape(const PictureShape &shape) override;
    void setSubtitleStyle(const SubtitleStyle &style) override;
    void takeScreenshot(const QString &path, bool withSubtitles) override;

    PlaybackState state() const override { return m_state; }
    qint64 positionMs() const override { return m_positionMs; }
    qint64 durationMs() const override { return m_durationMs; }
    double volume() const override { return m_volume; }
    double speed() const override { return m_speed; }
    bool hasVideo() const override { return m_hasVideo; }
    StreamStats streamStats() const override;
    QList<Chapter> chapters() const override { return m_chapters; }

    /// Keeps only scheme and host of the addresses in a log line: user names,
    /// paths and queries can hold passwords and keys (debrid links do).
    static QString withoutSecrets(QString text);

private:
    void processEvents();
    void handleFileLoaded();
    void handleLogMessage(const mpv_event_log_message &message);
    void handlePropertyChange(const mpv_event &event);
    void handleLoadReply(const mpv_event &event);
    void advance();
    void handleEndOfFile(const mpv_event_end_file &end);
    void fail(PlaybackErrorKind kind, const QString &message);
    void unload(PlaybackState state);
    void updateLoadedState();
    /// Makes new files start with the current equalizer. Clicks if something
    /// is playing, so it waits for a moment that interrupts the sound anyway.
    void storeEqualizer();
    void adjustEqualizer();
    void readAudioDevices(const mpv_node &list);
    void readPictureSize(const mpv_node &params);
    void cropPicture();
    void setTracks(const QList<MediaTrack> &tracks);
    void readChapters(const mpv_node &list);
    void setChapters(const QList<Chapter> &chapters);

    void command(const QList<QByteArray> &arguments, quint64 replyId = 0);
    void requestProperty(quint64 id, const char *name, mpv_format format);
    void setFlag(const char *property, bool value);
    void setText(const char *property, const QByteArray &value);
    void setHeaders(const QMap<QString, QString> &headers);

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
    QList<AudioDevice> m_audioDevices;
    QList<MediaTrack> m_tracks;
    QList<Chapter> m_chapters;

    /// As it is in the file.
    struct PictureSize {
        int width = 0;
        int height = 0;
        double aspect = 0; ///< As it is meant to be seen.
        bool isTurned = false; ///< By 90 degrees when it is shown.
        bool operator==(const PictureSize &) const = default;
    };
    PictureSize m_pictureSize;
    PictureShape m_shape;
    QHash<quint64, QString> m_screenshots; ///< Paths of those not yet written.
    quint64 m_screenshotId = 0;

    EqualizerGains m_equalizer{};
    bool m_hasEqualizer = false;    ///< mpv's filter exists, perhaps set to zero.
    bool m_equalizerStored = true;  ///< New files start with m_equalizer.

    // mpv works asynchronously, so events about an earlier file can still
    // arrive after load() or stop(). These identify the file that counts.
    quint64 m_loadId = 0;
    qint64 m_expectedEntry = -1;
    qint64 m_startedEntry = -1;
    quint64 m_nextId = 0;
    qint64 m_nextEntry = -1; ///< Waiting in mpv's playlist, or -1.
    bool m_loaded = false;
    bool m_isLocal = true;
    StreamRequest m_prepared;
    bool m_isPrepared = false; ///< The current item is the prepared one.
    QString m_httpError; ///< For example "HTTP error 403 Forbidden".
    QHash<QString, int> m_logged; ///< How often each message came, leaving out its numbers.

    bool m_paused = false;
    bool m_buffering = false;
    bool m_seeking = false;
};

} // namespace tempest
