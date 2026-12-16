#pragma once

#include "Library/LibraryTypes.h"
#include "Playback/IPlaybackEngine.h"
#include "Settings/ISettingsStore.h"

#include <QObject>
#include <QUrl>

namespace tempest {

/// What the user interface sees of playback. Adds to the engine: a title, a
/// list of tracks to play in order, mute, replay after the end, readable errors
/// and a remembered volume.
class PlaybackController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString title READ title NOTIFY mediaChanged)
    Q_PROPERTY(QString artist READ artist NOTIFY mediaChanged)
    /// Library details of the current item; empty if it was opened as a file.
    Q_PROPERTY(QString trackId READ trackId NOTIFY mediaChanged)
    Q_PROPERTY(QString artworkKey READ artworkKey NOTIFY mediaChanged)
    Q_PROPERTY(bool hasMedia READ hasMedia NOTIFY mediaChanged)
    Q_PROPERTY(bool hasNext READ hasNext NOTIFY mediaChanged)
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
    /// Both objects must outlive the controller.
    PlaybackController(IPlaybackEngine &engine, ISettingsStore &settings, QObject *parent = nullptr);

    QString title() const { return m_title; }
    QString artist() const { return m_current.artist; }
    QString trackId() const { return m_current.id; }
    QString artworkKey() const { return m_current.artworkKey; }
    /// True once something was opened, also after it finished.
    bool hasMedia() const { return m_source.isValid(); }
    bool hasNext() const { return m_index + 1 < m_list.size(); }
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

    /// Plays a single item and forgets the list of tracks.
    Q_INVOKABLE void open(const QUrl &source);
    /// Plays the tracks in order, starting with the one at the index.
    void playTracks(const QList<TrackItem> &tracks, qsizetype index);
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
    void load(const QUrl &source, const QString &title, const TrackItem &track);
    void playAt(qsizetype index);
    void applyVolume();
    void setErrorText(const QString &text);

    IPlaybackEngine &m_engine;
    ISettingsStore &m_settings;
    QUrl m_source;
    QString m_title;
    TrackItem m_current;
    QList<TrackItem> m_list;
    qsizetype m_index = -1;
    QString m_errorText;
    double m_volume = 1.0;
    bool m_muted = false;
};

} // namespace tempest
