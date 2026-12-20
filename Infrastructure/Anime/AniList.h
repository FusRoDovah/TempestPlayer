#pragma once

#include "Anime/IAnimeFinder.h"

#include <QElapsedTimer>
#include <QJsonArray>
#include <QObject>
#include <QTimer>

class QNetworkAccessManager;
class QNetworkReply;

namespace tempest {

/// Looks anime up at anilist.co, without an account. Sends the title of a
/// series, nothing else. Asks no more often than the service allows, and
/// keeps answers and covers in a folder.
class AniList : public QObject, public IAnimeFinder {
    Q_OBJECT

public:
    struct Options {
        QString folder; ///< Empty to keep nothing; then there are no covers.
        QUrl address{QStringLiteral("https://graphql.anilist.co")};
        int gapMs = 2100; ///< Between requests; 30 a minute are allowed.
    };

    explicit AniList(Options options, QObject *parent = nullptr);

    void find(const Query &query, Done done) override;
    void cancel() override;
    void loadCover(const AnimeEntry &entry, CoverDone done) override;

    static QList<AnimeEntry> entriesOf(const QJsonArray &media);
    /// Without markup, hidden spoilers and the name of the source.
    static QString plainText(const QString &description);

private:
    struct Answer {
        QJsonArray media;
        bool isOld = false;
    };
    QString fileFor(const Query &query) const;
    std::optional<Answer> kept(const Query &query) const;
    void keep(const QJsonArray &media) const;
    void schedule(qint64 waitMs = 0);
    void ask();
    void fail();

    const Options m_options;
    QNetworkAccessManager *m_network;
    QNetworkReply *m_reply = nullptr;
    QTimer m_delay;
    QElapsedTimer m_lastAsked;
    Query m_query;
    Done m_done;
    qint64 m_pausedUntilMs = 0; ///< The server asked to wait.
};

} // namespace tempest
