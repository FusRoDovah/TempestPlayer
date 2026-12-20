#pragma once

#include "Lyrics/ILyricsFinder.h"

#include <QDeadlineTimer>
#include <QJsonArray>
#include <QObject>
#include <QTimer>
#include <QUrl>

class QNetworkAccessManager;
class QNetworkReply;

namespace tempest {

/// Looks lyrics up at lrclib.net, a free service without accounts. Sends the
/// names of the artist, album and song and its length, nothing else. Keeps the
/// answers in a folder, so that each song is asked for only once.
class LrclibLyrics : public QObject, public ILyricsFinder {
    Q_OBJECT

public:
    struct Options {
        QString folder; ///< Empty to keep nothing.
        QUrl address{QStringLiteral("https://lrclib.net/api/")};
        int delayMs = 400; ///< Skipping through songs asks for none of them.
    };

    explicit LrclibLyrics(Options options, QObject *parent = nullptr);

    void find(const Song &song, Done done) override;
    void cancel() override;

    /// The lyrics of the record that is the song, preferably with times.
    static QString lyricsFor(const Song &song, const QJsonArray &records);

private:
    QString fileFor(const Song &song) const;
    void ask(const QString &path, const QList<std::pair<QString, QString>> &query,
             std::function<void(int status, const QByteArray &body)> answered);
    void askExactly();
    void search();
    void settle(const QString &lyrics);
    void fail();

    const Options m_options;
    QNetworkAccessManager *m_network;
    QNetworkReply *m_reply = nullptr;
    QTimer m_delay;
    QDeadlineTimer m_pause; ///< The server asked to wait.
    Song m_song;
    Done m_done;
};

} // namespace tempest
