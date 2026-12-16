#pragma once

#include "Playback/IPlaybackEngine.h"
#include "Settings/ISettingsStore.h"

#include <QObject>
#include <QUrl>

namespace tempest {

/// What the user interface sees of playback. Adds to the engine: a title,
/// mute, replay after the end, readable errors and a remembered volume.
class PlaybackController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString title READ title NOTIFY titleChanged)
    Q_PROPERTY(bool hasMedia READ hasMedia NOTIFY titleChanged)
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
    /// True once something was opened, also after it finished.
    bool hasMedia() const { return m_source.isValid(); }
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

    Q_INVOKABLE void open(const QUrl &source);
    /// Pauses or resumes. Starts over if the item finished or failed.
    Q_INVOKABLE void togglePlay();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void seek(qint64 positionMs);
    Q_INVOKABLE void seekBy(qint64 offsetMs);

signals:
    void titleChanged();
    void stateChanged();
    void hasVideoChanged();
    void positionChanged();
    void durationChanged();
    void volumeChanged();
    void speedChanged();
    void errorTextChanged();
    void finished();

private:
    void applyVolume();
    void setErrorText(const QString &text);

    IPlaybackEngine &m_engine;
    ISettingsStore &m_settings;
    QUrl m_source;
    QString m_title;
    QString m_errorText;
    double m_volume = 1.0;
    bool m_muted = false;
};

} // namespace tempest
