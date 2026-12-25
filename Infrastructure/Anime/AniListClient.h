#pragma once

#include <QElapsedTimer>
#include <QJsonObject>
#include <QObject>
#include <QTimer>
#include <QUrl>

#include <functional>

class QNetworkAccessManager;
class QNetworkReply;

namespace tempest {

/// Sends questions to AniList one after another, no more often than the
/// service allows, and waits when it asks to.
class AniListClient : public QObject {
    Q_OBJECT

public:
    struct Options {
        QUrl address{QStringLiteral("https://graphql.anilist.co")};
        int gapMs = 2100; ///< Between requests; 30 a minute are allowed.
    };
    struct Answer {
        QJsonValue data; ///< Null if it did not work.
        int status = 0;  ///< 0 if the service could not be reached.
        QString error;
    };
    using Done = std::function<void(const Answer &answer)>;

    AniListClient() : AniListClient(Options{}) {}
    explicit AniListClient(Options options, QObject *parent = nullptr);

    /// Returns a number for cancel(). Urgent questions go before all others.
    int ask(const QString &query, const QJsonObject &variables, Done done, const QString &token = {}, bool urgent = false);
    /// The question is never answered then.
    void cancel(int id);

    QUrl address() const { return m_options.address; }
    QNetworkAccessManager &network() { return *m_network; }

private:
    struct Question {
        int id;
        QByteArray body;
        QString token;
        Done done;
    };
    void schedule();
    void send();
    void receive();

    const Options m_options;
    QNetworkAccessManager *m_network;
    QNetworkReply *m_reply = nullptr; ///< Of the first question.
    QList<Question> m_questions;
    QTimer m_delay;
    QElapsedTimer m_lastSent;
    qint64 m_pausedUntilMs = 0;
    int m_lastId = 0;
};

} // namespace tempest
