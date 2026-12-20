#pragma once

#include "Anime/IAnimeAccount.h"
#include "Secrets/ISecretStore.h"

#include <QJsonValue>
#include <QTimer>

class QTcpServer;
class QTcpSocket;

namespace tempest {

class AniListClient;

/// The user's list at anilist.co. Signs in with the method for applications
/// that cannot keep a secret: the browser returns to a page that only exists
/// on this computer, while signing in. The sign-in is valid for a year and
/// stays in the secret store.
class AniListAccount : public IAnimeAccount {
    Q_OBJECT

public:
    static constexpr quint16 kPort = 43822;

    /// Both must outlive the object. The client ID may be empty; then the user
    /// has to enter one.
    AniListAccount(AniListClient &client, ISecretStore &secrets, QString clientId, QObject *parent = nullptr);

    bool needsClientId() const override { return m_needsClientId; }
    QString clientId() const override { return m_clientId; }
    void setClientId(const QString &clientId) override;
    bool isSignedIn() const override { return !m_token.isEmpty(); }
    bool isSigningIn() const override;
    void signIn() override;
    void cancelSignIn() override;
    void signOut() override;
    void loadList(ListDone done) override;
    void save(int id, const Change &change, SaveDone done) override;

private:
    void acceptBrowser();
    void answerBrowser(QTcpSocket *socket, const QByteArray &request);
    void finishSignIn(const QByteArray &form);
    void stopListening();
    void ask(const QString &query, const QJsonObject &variables, bool urgent, std::function<void(const QJsonValue &data)> done);
    void askForList(ListDone done);

    AniListClient &m_client;
    ISecretStore &m_secrets;
    const bool m_needsClientId;
    QString m_clientId;
    QString m_token;
    int m_userId = 0;
    QString m_userName;
    QTcpServer *m_server;
    QTimer m_signInTimeout;
    QString m_state; ///< Proves that a sign-in was started here.
};

} // namespace tempest
