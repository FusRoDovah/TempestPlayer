#pragma once

#include <QJsonDocument>
#include <QObject>
#include <QUrl>

#include <functional>

class QNetworkAccessManager;

namespace tempest {

class SpotifyAuth;

/// Calls Spotify's Web API with the signed-in user's token. Gets a new token
/// when the old one is refused, and waits when Spotify asks for it.
class SpotifyApi : public QObject {
    Q_OBJECT

public:
    struct Answer {
        int status = 0; ///< HTTP status, or 0 without an answer.
        QJsonDocument json;
        QString reason; ///< Spotify's reason, such as "PREMIUM_REQUIRED".
        bool ok() const { return status >= 200 && status < 300; }
    };
    using Done = std::function<void(const Answer &answer)>;

    /// Both must outlive the object.
    SpotifyApi(SpotifyAuth &auth, QNetworkAccessManager &network,
               QUrl base = QUrl(QStringLiteral("https://api.spotify.com/v1/")), QObject *parent = nullptr);

    /// The path is relative to the base, or a full address from a "next" field.
    void get(const QString &path, Done done);
    void send(const QByteArray &verb, const QString &path, const QJsonDocument &body = {}, Done done = {});
    /// Follows "next" until there are no more pages or the limit is reached.
    /// The items lie at itemsKey, inside listKey if that is set.
    void getAll(const QString &path, const QString &listKey, int limit, std::function<void(const QJsonArray &items)> done);

signals:
    /// Spotify answered with an error that the user should know about.
    void failed(const Answer &answer);

private:
    void call(const QByteArray &verb, const QUrl &url, const QJsonDocument &body, Done done, int attempt);

    SpotifyAuth &m_auth;
    QNetworkAccessManager &m_network;
    const QUrl m_base;
};

} // namespace tempest
