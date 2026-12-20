#pragma once

#include "Models/PlayQueue.h"
#include "Playback/IPlaybackEngine.h"
#include "Settings/ISettingsStore.h"

#include <QObject>
#include <QUrl>
#include <QVariant>

#include <optional>

namespace tempest {

/// What the user interface sees of playback. Adds to the engine: a title, a
/// list of tracks to play in order, mute, replay after the end, readable errors
/// and a remembered volume.
class PlaybackController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString title READ title NOTIFY titleChanged)
    Q_PROPERTY(QString artist READ artist NOTIFY detailsChanged)
    /// The artist's names one by one; empty if it was opened as a file.
    Q_PROPERTY(QStringList artists READ artists NOTIFY detailsChanged)
    Q_PROPERTY(QString album READ album NOTIFY detailsChanged)
    /// For example "FLAC 24-bit · 96 kHz".
    Q_PROPERTY(QString quality READ quality NOTIFY detailsChanged)
    /// The volume change in dB that evens out this track; undefined if none.
    Q_PROPERTY(QVariant gain READ gain NOTIFY gainChanged)
    /// Library details of the current item; empty if it was opened as a file.
    Q_PROPERTY(QString trackId READ trackId NOTIFY mediaChanged)
    Q_PROPERTY(QString artworkKey READ artworkKey NOTIFY detailsChanged)
    Q_PROPERTY(QUrl source READ source NOTIFY mediaChanged)
    Q_PROPERTY(bool hasMedia READ hasMedia NOTIFY mediaChanged)
    Q_PROPERTY(tempest::PlayQueue *queue READ queue CONSTANT)
    Q_PROPERTY(bool hasNext READ hasNext NOTIFY hasNextChanged)
    Q_PROPERTY(bool shuffle READ shuffle WRITE setShuffle NOTIFY shuffleChanged)
    /// Applies to the queue, not to single files.
    Q_PROPERTY(Repeat repeat READ repeat WRITE setRepeat NOTIFY repeatChanged)
    Q_PROPERTY(Loudness loudness READ loudness WRITE setLoudness NOTIFY loudnessChanged)
    Q_PROPERTY(bool playing READ isPlaying NOTIFY stateChanged)
    Q_PROPERTY(bool busy READ isBusy NOTIFY stateChanged)
    Q_PROPERTY(bool hasVideo READ hasVideo NOTIFY hasVideoChanged)
    Q_PROPERTY(qint64 position READ position NOTIFY positionChanged)
    Q_PROPERTY(qint64 duration READ duration NOTIFY durationChanged)
    Q_PROPERTY(double volume READ volume WRITE setVolume NOTIFY volumeChanged)
    Q_PROPERTY(bool muted READ isMuted WRITE setMuted NOTIFY volumeChanged)
    Q_PROPERTY(double speed READ speed WRITE setSpeed NOTIFY speedChanged)
    Q_PROPERTY(QString errorText READ errorText NOTIFY errorTextChanged)

public:
    enum Repeat { RepeatOff, RepeatAll, RepeatOne };
    Q_ENUM(Repeat)
    /// How to even out loudness; see LoudnessMode.
    enum Loudness { LoudnessOff, LoudnessTrack, LoudnessAlbum };
    Q_ENUM(Loudness)

    /// Both objects must outlive the controller.
    PlaybackController(IPlaybackEngine &engine, ISettingsStore &settings, QObject *parent = nullptr);

    QString title() const { return m_title; }
    QUrl source() const { return m_source; }
    QString artist() const { return m_current.artist; }
    QStringList artists() const { return m_current.artists; }
    QString album() const { return m_current.album; }
    QString quality() const { return qualityText(m_current); }
    QVariant gain() const;
    QString trackId() const { return m_current.id; }
    QString artworkKey() const { return m_current.artworkKey; }
    /// True once something was opened, also after it finished.
    bool hasMedia() const { return m_source.isValid(); }
    PlayQueue *queue() { return &m_queue; }
    bool hasNext() const;
    bool shuffle() const { return m_queue.isShuffled(); }
    Repeat repeat() const { return m_repeat; }
    Loudness loudness() const { return m_loudness; }
    PlaybackState state() const { return m_engine.state(); }
    bool isPlaying() const { return m_engine.state() == PlaybackState::Playing || isBusy(); }
    /// Loading or waiting for data.
    bool isBusy() const;
    bool hasVideo() const { return m_engine.hasVideo(); }
    qint64 position() const { return m_engine.positionMs(); }
    qint64 duration() const { return m_engine.durationMs(); }
    double volume() const { return m_volume; }
    bool isMuted() const { return m_muted; }
    double speed() const { return m_engine.speed(); }
    QString errorText() const { return m_errorText; }

    void setVolume(double volume);
    void setMuted(bool muted);
    void setSpeed(double speed);
    void setShuffle(bool shuffle);
    void setRepeat(Repeat repeat);
    void setLoudness(Loudness loudness);

    /// Plays a single item and clears the queue. Without a title it is named
    /// after the file.
    Q_INVOKABLE void open(const QUrl &source, qint64 startMs = 0, const QString &title = {});
    /// Replaces the queue and plays from the index. With -1 it starts at the
    /// beginning, or anywhere if shuffling.
    void playTracks(const QList<TrackItem> &tracks, int index);
    /// Adds tracks to the end or right after the current one. Starts playing
    /// if nothing was opened yet.
    void enqueue(const QList<TrackItem> &tracks, bool next);
    /// Shows the queue from last time without playing it.
    void restoreQueue(const QList<TrackItem> &tracks, int index);
    /// Takes over new tags of tracks in the queue, without touching playback.
    void updateDetails(const QList<TrackItem> &tracks);
    Q_INVOKABLE void playQueueRow(int row);
    Q_INVOKABLE void moveInQueue(int from, int to);
    /// Continues with the next track if this one was playing.
    Q_INVOKABLE void removeFromQueue(int row);
    /// The current track plays on.
    Q_INVOKABLE void clearQueue();
    Q_INVOKABLE void next();
    /// Starts the current track over, or goes back if it only just began.
    Q_INVOKABLE void previous();
    /// Pauses or resumes. Starts over if the item finished or failed.
    Q_INVOKABLE void togglePlay();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void seek(qint64 positionMs);
    Q_INVOKABLE void seekBy(qint64 offsetMs);

signals:
    void mediaChanged();
    /// Also when the same track got new tags.
    void detailsChanged();
    /// The same item got another title.
    void titleChanged();
    void hasNextChanged();
    void shuffleChanged();
    void repeatChanged();
    void loudnessChanged();
    void gainChanged();
    void stateChanged();
    void hasVideoChanged();
    void positionChanged();
    void durationChanged();
    void volumeChanged();
    void speedChanged();
    void errorTextChanged();
    /// The item, or the last of the tracks, played to its end.
    void finished();

private:
    /// Makes the item current without loading it.
    void setMedia(const QUrl &source, const QString &title, const TrackItem &track);
    void setMediaFromQueue(int row);
    void restart();
    void load(qint64 startMs = 0);
    /// The row that plays after the current one, or -1.
    int rowAfterEnd() const;
    /// Tells the engine what follows, so that it can continue without a gap.
    void prepareNext();
    void applyLoudness();
    void applyVolume();
    void setErrorText(const QString &text);
    QString describe(const PlaybackError &error) const;

    IPlaybackEngine &m_engine;
    ISettingsStore &m_settings;
    QUrl m_source;
    QString m_title;
    TrackItem m_current;
    PlayQueue m_queue;
    Repeat m_repeat = RepeatOff;
    Loudness m_loudness = LoudnessOff;
    std::optional<QUrl> m_next; ///< What the engine was told.
    QString m_errorText;
    double m_volume = 1.0;
    bool m_muted = false;
};

} // namespace tempest
