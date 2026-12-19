#pragma once

#include "Secrets/ISecretStore.h"

#include <QDateTime>
#include <QObject>
#include <QTimer>
#include <QUrl>

#include <functional>

class QNetworkAccessManager;
class QTcpServer;

namespace tempest {

/// Signs in to Spotify with PKCE, the method for apps that cannot keep a secret.
/// The browser returns to a page that only exists on this computer, while
/// signing in. Keeps the Client ID and the refresh token in the secret store.
class SpotifyAuth : public QObject {
    Q_OBJECT

public:
    static constexpr quint16 kPort = 43821;

    struct Endpoints {
        QUrl authorize{QStringLiteral("https://accounts.spotify.com/authorize")};
        QUrl token{QStringLiteral("https://accounts.spotify.com/api/token")};
    };

    /// Both must outlive the object.
    SpotifyAuth(ISecretStore &secrets, QNetworkAccessManager &network, Endpoints endpoints = {},
                QObject *parent = nullptr);

    QString clientId() const { return m_clientId; }
    void setClientId(const QString &clientId);
    /// There is a sign-in to use, though it may have expired.
    bool hasSession() const { return !m_refreshToken.isEmpty(); }
    bool isSigningIn() const;

    /// Asks the browser to show Spotify's sign-in page; see browserRequested().
    void signIn();
    void cancelSignIn();
    /// Forgets the sign-in, also on this computer's secret store.
    void signOut();

    /// Calls back with an access token, or with an empty text if there is none.
    void withToken(std::function<void(const QString &token)> use);
    /// The token stopped working early; the next withToken() gets a new one.
    void tokenRejected() { m_expiresAt = {}; }

signals:
    void browserRequested(const QUrl &url);
    void sessionChanged();
    void signingInChanged();
    /// For the user, for example "The sign-in has expired".
    void problem(const QString &text);

private:
    void acceptBrowser();
    void finishSignIn(const QString &code);
    void requestToken(const QList<std::pair<QString, QString>> &form, bool signingIn);
    void setRefreshToken(const QString &token);
    void stopListening();

    ISecretStore &m_secrets;
    QNetworkAccessManager &m_network;
    const Endpoints m_endpoints;
    QString m_clientId;
    QString m_refreshToken;
    QString m_accessToken;
    QDateTime m_expiresAt;
    QList<std::function<void(const QString &)>> m_waiting;
    bool m_refreshing = false;

    QTcpServer *m_server;
    QTimer m_signInTimeout;
    QString m_verifier;
    QString m_state;
};

} // namespace tempest
