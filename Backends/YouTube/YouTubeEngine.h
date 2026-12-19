#pragma once

#include "Playback/IPlaybackEngine.h"
#include "Playback/YouTubeLink.h"

#include <QJsonObject>
#include <QTimer>

class QTcpServer;
class QTcpSocket;

namespace tempest {

/// Plays YouTube links with YouTube's own player, inside a web view that the
/// user interface provides. The view shows page() and runs the scripts from
/// scriptRequested().
///
/// YouTube only accepts players inside a page with a proper address. That page
/// comes from a small web server here, which only this computer can reach. Its
/// addresses contain a secret, so that other programs cannot use it.
///
/// YouTube does not allow playing while its player cannot be seen. The user
/// interface has to report that with setShown().
class YouTubeEngine : public IPlaybackEngine {
    Q_OBJECT
    /// Empty while no view is needed.
    Q_PROPERTY(QUrl page READ page NOTIFY pageChanged)
    /// The current video on YouTube's website.
    Q_PROPERTY(QUrl website READ website NOTIFY pageChanged)
    Q_PROPERTY(bool shown READ isShown WRITE setShown NOTIFY shownChanged)

public:
    explicit YouTubeEngine(QObject *parent = nullptr);
    ~YouTubeEngine() override;

    QUrl page() const { return m_page; }
    QUrl website() const { return m_page.isEmpty() ? QUrl() : m_link.address(); }
    bool isShown() const { return m_shown; }
    void setShown(bool shown);

    void load(const QUrl &source, const LoadOptions &options = {}) override;
    void setNext(const std::optional<QUrl> &) override {}
    /// Asks to be shown first if necessary.
    void play() override;
    void pause() override;
    void stop() override;
    void seek(qint64 positionMs) override;
    void setVolume(double volume) override;
    void setSpeed(double speed) override;
    // YouTube's player has its own menus for these.
    QList<MediaTrack> tracks() const override { return {}; }
    void selectTrack(TrackKind, int) override {}
    void addSubtitles(const QUrl &) override { emit subtitlesRejected(); }
    void setDelay(TrackKind, qint64) override {}
    // The sound does not pass through the application.
    void setLoudnessMode(LoudnessMode) override {}
    void setEqualizer(const EqualizerGains &) override {}
    QList<AudioDevice> audioDevices() const override { return {}; }
    void setAudioDevice(const QString &) override {}

    PlaybackState state() const override { return m_state; }
    qint64 positionMs() const override { return m_positionMs; }
    qint64 durationMs() const override { return m_durationMs; }
    double volume() const override { return m_volume; }
    double speed() const override { return m_speed; }
    bool hasVideo() const override { return m_hasVideo; }

signals:
    void pageChanged();
    void shownChanged();
    void scriptRequested(const QString &script);
    /// Playback should go on, but the player is not visible.
    void showRequested();

private:
    void accept();
    void read(QTcpSocket &socket);
    void answer(QTcpSocket &socket, const QByteArray &status, const QByteArray &body = {}) const;
    void follow(const QJsonObject &report);
    void fail(PlaybackErrorKind kind, const QString &message);
    void reset(PlaybackState state);
    void script(const QString &call);

    void setState(PlaybackState state);
    void setPosition(qint64 positionMs);
    void setDuration(qint64 durationMs);
    void setHasVideo(bool hasVideo);

    QTcpServer *m_server;
    const QByteArray m_secret;
    QTimer m_patience; ///< Ends the wait for YouTube.
    int m_loadId = 0;

    YouTubeLink m_link;
    QUrl m_page;
    bool m_startPaused = false;
    bool m_ready = false;
    bool m_shown = true;
    bool m_playWhenShown = false;
    int m_seeks = 0; ///< Tells reports from before a seek.
    QString m_title;

    PlaybackState m_state = PlaybackState::Stopped;
    qint64 m_positionMs = 0;
    qint64 m_durationMs = -1;
    double m_volume = 1.0;
    double m_speed = 1.0;
    bool m_hasVideo = false;
};

} // namespace tempest
