#include "SpotifyAuth.h"

#include <QCryptographicHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRandomGenerator>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUrlQuery>

#include <chrono>

using namespace std::chrono_literals;

namespace tempest {
namespace {

Q_LOGGING_CATEGORY(lcSpotify, "tempest.spotify")

const QString kClientIdKey = QStringLiteral("spotify/clientId");
const QString kRefreshTokenKey = QStringLiteral("spotify/refreshToken");
const QString kScopes = QStringLiteral(
    "user-library-read playlist-read-private playlist-read-collaborative user-follow-read user-read-recently-played "
    "user-top-read user-read-playback-state user-modify-playback-state user-read-currently-playing");

QString randomText(int length)
{
    static const QString characters = QStringLiteral("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789");
    QString text;
    for (int i = 0; i < length; ++i)
        text += characters.at(QRandomGenerator::system()->bounded(int(characters.size())));
    return text;
}

QByteArray page(const QString &message)
{
    return QStringLiteral("<!doctype html><meta charset=\"utf-8\"><title>TempestPlayer</title>"
                          "<body style=\"background:#080F11;color:#DCE4E5;font:16px sans-serif;padding:48px\">"
                          "<h2>%1</h2><p>You can close this tab now.</p></body>")
        .arg(message.toHtmlEscaped())
        .toUtf8();
}

} // namespace

SpotifyAuth::SpotifyAuth(ISecretStore &secrets, QNetworkAccessManager &network, Endpoints endpoints, QObject *parent)
    : QObject(parent), m_secrets(secrets), m_network(network), m_endpoints(std::move(endpoints)),
      m_server(new QTcpServer(this))
{
    m_clientId = secrets.read(kClientIdKey).value;
    m_refreshToken = secrets.read(kRefreshTokenKey).value;
    connect(m_server, &QTcpServer::newConnection, this, &SpotifyAuth::acceptBrowser);
    m_signInTimeout.setSingleShot(true);
    m_signInTimeout.setInterval(5min);
    connect(&m_signInTimeout, &QTimer::timeout, this, &SpotifyAuth::cancelSignIn);
}

bool SpotifyAuth::isSigningIn() const
{
    return m_server->isListening();
}

void SpotifyAuth::setClientId(const QString &clientId)
{
    const QString trimmed = clientId.trimmed();
    if (trimmed == m_clientId)
        return;
    // A sign-in belongs to the Client ID it was made with.
    signOut();
    m_clientId = trimmed;
    if (trimmed.isEmpty())
        m_secrets.remove(kClientIdKey);
    else
        m_secrets.write(kClientIdKey, trimmed);
}

void SpotifyAuth::signIn()
{
    if (m_clientId.isEmpty())
        return emit problem(tr("Enter the Client ID of your Spotify app first."));
    if (!isSigningIn() && !m_server->listen(QHostAddress::LocalHost, kPort))
        return emit problem(tr("Port %1 is in use by another program, so the sign-in cannot return here.").arg(kPort));
    m_verifier = randomText(64);
    m_state = randomText(24);
    const QByteArray challenge = QCryptographicHash::hash(m_verifier.toLatin1(), QCryptographicHash::Sha256)
                                     .toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("client_id"), m_clientId);
    query.addQueryItem(QStringLiteral("response_type"), QStringLiteral("code"));
    query.addQueryItem(QStringLiteral("redirect_uri"), QStringLiteral("http://127.0.0.1:%1/callback").arg(kPort));
    query.addQueryItem(QStringLiteral("code_challenge_method"), QStringLiteral("S256"));
    query.addQueryItem(QStringLiteral("code_challenge"), QString::fromLatin1(challenge));
    query.addQueryItem(QStringLiteral("state"), m_state);
    query.addQueryItem(QStringLiteral("scope"), QString(kScopes).replace(u' ', QStringLiteral("%20")));
    QUrl url = m_endpoints.authorize;
    url.setQuery(query);
    m_signInTimeout.start();
    emit signingInChanged();
    emit browserRequested(url);
}

void SpotifyAuth::cancelSignIn()
{
    stopListening();
}

void SpotifyAuth::stopListening()
{
    m_signInTimeout.stop();
    if (!m_server->isListening())
        return;
    m_server->close();
    emit signingInChanged();
}

void SpotifyAuth::signOut()
{
    m_accessToken.clear();
    m_expiresAt = {};
    setRefreshToken({});
}

void SpotifyAuth::acceptBrowser()
{
    while (QTcpSocket *socket = m_server->nextPendingConnection()) {
        connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
        connect(socket, &QTcpSocket::readyRead, this, [this, socket] {
            const QByteArray head = socket->peek(8192);
            if (!head.contains("\r\n"))
                return;
            const QList<QByteArray> line = head.first(head.indexOf("\r\n")).split(' ');
            const QUrl target(QString::fromLatin1(line.value(1)));
            const QUrlQuery query(target);
            QString message;
            if (line.value(0) != "GET" || target.path() != u"/callback") {
                socket->write("HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
                socket->disconnectFromHost();
                return;
            }
            if (query.queryItemValue(QStringLiteral("state")) != m_state || m_state.isEmpty()) {
                message = tr("This sign-in was not started by TempestPlayer.");
            } else if (const QString error = query.queryItemValue(QStringLiteral("error")); !error.isEmpty()) {
                message = tr("Spotify did not allow the sign-in.");
                emit problem(message);
                stopListening();
            } else {
                message = tr("Signed in to Spotify.");
                finishSignIn(query.queryItemValue(QStringLiteral("code")));
            }
            const QByteArray body = page(message);
            socket->write("HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nConnection: close\r\n"
                          "Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body);
            socket->disconnectFromHost();
        });
    }
}

void SpotifyAuth::finishSignIn(const QString &code)
{
    m_state.clear(); // Only once.
    stopListening();
    requestToken({{QStringLiteral("grant_type"), QStringLiteral("authorization_code")},
                  {QStringLiteral("code"), code},
                  {QStringLiteral("redirect_uri"), QStringLiteral("http://127.0.0.1:%1/callback").arg(kPort)},
                  {QStringLiteral("client_id"), m_clientId},
                  {QStringLiteral("code_verifier"), m_verifier}},
                 true);
}

void SpotifyAuth::withToken(std::function<void(const QString &)> use)
{
    if (!m_accessToken.isEmpty() && m_expiresAt.isValid() && QDateTime::currentDateTimeUtc() < m_expiresAt)
        return use(m_accessToken);
    if (m_refreshToken.isEmpty() || m_clientId.isEmpty())
        return use({});
    m_waiting.append(std::move(use));
    if (m_refreshing)
        return;
    m_refreshing = true;
    requestToken({{QStringLiteral("grant_type"), QStringLiteral("refresh_token")},
                  {QStringLiteral("refresh_token"), m_refreshToken},
                  {QStringLiteral("client_id"), m_clientId}},
                 false);
}

void SpotifyAuth::requestToken(const QList<std::pair<QString, QString>> &form, bool signingIn)
{
    QUrlQuery body;
    for (const auto &[name, value] : form)
        body.addQueryItem(name, QString::fromLatin1(QUrl::toPercentEncoding(value)));
    QNetworkRequest request(m_endpoints.token);
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
    QNetworkReply *reply = m_network.post(request, body.toString(QUrl::FullyEncoded).toLatin1());
    connect(reply, &QNetworkReply::finished, this, [this, reply, signingIn] {
        reply->deleteLater();
        const QJsonObject answer = QJsonDocument::fromJson(reply->readAll()).object();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        m_refreshing = false;
        if (status == 200 && answer.contains(u"access_token")) {
            m_accessToken = answer.value(u"access_token").toString();
            // A minute early, so that no request starts with a dying token.
            m_expiresAt = QDateTime::currentDateTimeUtc().addSecs(answer.value(u"expires_in").toInt(3600) - 60);
            if (const QString refresh = answer.value(u"refresh_token").toString(); !refresh.isEmpty())
                setRefreshToken(refresh);
        } else {
            m_accessToken.clear();
            const QString error = answer.value(u"error").toString();
            qCWarning(lcSpotify, "Token request failed: HTTP %d %s", status, qPrintable(error));
            if (error == u"invalid_grant" && !signingIn) {
                // Sign-ins end after six months, or when the user withdrew access.
                setRefreshToken({});
                emit problem(tr("The Spotify sign-in has expired. Please sign in again."));
            } else if (error == u"invalid_client") {
                emit problem(tr("Spotify does not know this Client ID."));
            } else if (reply->error() != QNetworkReply::NoError && status == 0) {
                emit problem(tr("Spotify cannot be reached."));
            } else {
                emit problem(tr("Spotify refused the sign-in (%1).").arg(error.isEmpty() ? QString::number(status) : error));
            }
        }
        const QString token = m_accessToken;
        for (const auto &use : std::exchange(m_waiting, {}))
            use(token);
    });
}

void SpotifyAuth::setRefreshToken(const QString &token)
{
    if (token == m_refreshToken)
        return;
    m_refreshToken = token;
    if (token.isEmpty())
        m_secrets.remove(kRefreshTokenKey);
    else if (m_secrets.write(kRefreshTokenKey, token) != SecretStatus::Ok)
        qCWarning(lcSpotify, "Could not keep the sign-in in the secret store");
    emit sessionChanged();
}

} // namespace tempest
