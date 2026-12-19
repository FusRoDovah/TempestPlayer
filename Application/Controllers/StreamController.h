#pragma once

#include "Playback/IPlaybackEngine.h"

#include <QObject>
#include <QTimer>
#include <QUrl>
#include <QVariant>

namespace tempest {

class PlaybackController;

/// The page for playing web addresses: checks what was typed, and describes the
/// stream that is playing and the last one that failed.
class StreamController : public QObject {
    Q_OBJECT
    /// The details are only kept up to date while someone looks at them.
    Q_PROPERTY(bool watching READ isWatching WRITE setWatching NOTIFY watchingChanged)
    /// A stream, not a file or a YouTube video, is loading or playing.
    Q_PROPERTY(bool active READ isActive NOTIFY statsChanged)
    Q_PROPERTY(bool buffering READ isBuffering NOTIFY statsChanged)
    Q_PROPERTY(int bufferPercent READ bufferPercent NOTIFY statsChanged)
    /// For example "14.2 Mbit/s".
    Q_PROPERTY(QString downloadSpeed READ downloadSpeed NOTIFY statsChanged)
    /// A list of {label, value}.
    Q_PROPERTY(QVariantList details READ details NOTIFY statsChanged)
    /// Without its query, which can contain access tokens.
    Q_PROPERTY(QString failedAddress READ failedAddress NOTIFY failedChanged)
    Q_PROPERTY(QString failedReason READ failedReason NOTIFY failedChanged)

public:
    /// Both must outlive the controller.
    StreamController(IPlaybackEngine &engine, PlaybackController &player, QObject *parent = nullptr);

    bool isWatching() const { return m_timer.isActive(); }
    bool isActive() const;
    bool isBuffering() const;
    int bufferPercent() const { return m_stats.bufferPercent; }
    QString downloadSpeed() const;
    QVariantList details() const;
    QString failedAddress() const;
    QString failedReason() const { return m_failedReason; }

    void setWatching(bool watching);

    /// Nothing if the text is no web address. "https://" may be left out.
    static std::optional<QUrl> addressFrom(const QString &text);
    static bool isYouTube(const QUrl &address);

    /// Returns false if the text is no address that can be played.
    Q_INVOKABLE bool open(const QString &text);
    Q_INVOKABLE void retry();

signals:
    void watchingChanged();
    void statsChanged();
    void failedChanged();
    void openRequested(const QUrl &address);

private:
    void update();
    void setFailed(const QUrl &address, const QString &reason);

    IPlaybackEngine &m_engine;
    PlaybackController &m_player;
    QTimer m_timer;
    StreamStats m_stats;
    QUrl m_failed;
    QString m_failedReason;
};

} // namespace tempest
