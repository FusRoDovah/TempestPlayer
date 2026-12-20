#include "AniListAccount.h"

#include "AniListClient.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUrlQuery>

#include <chrono>

using namespace std::chrono_literals;

namespace tempest {
namespace {

const QString kTokenKey = QStringLiteral("anilist/accessToken");
const QString kClientIdKey = QStringLiteral("anilist/clientId");
constexpr qsizetype kLargestRequest = 64 * 1024;

const QList<std::pair<IAnimeAccount::Status, QString>> &statusNames()
{
    using Status = IAnimeAccount::Status;
    static const QList<std::pair<Status, QString>> names{
        {Status::Watching, QStringLiteral("CURRENT")},  {Status::Planned, QStringLiteral("PLANNING")},
        {Status::Paused, QStringLiteral("PAUSED")},     {Status::Dropped, QStringLiteral("DROPPED")},
        {Status::Completed, QStringLiteral("COMPLETED")}, {Status::Rewatching, QStringLiteral("REPEATING")},
    };
    return names;
}

std::optional<IAnimeAccount::Entry> entryOf(const QJsonValue &value)
{
    const auto &names = statusNames();
    const auto name = std::ranges::find(names, value[u"status"].toString(), &std::pair<IAnimeAccount::Status, QString>::second);
    if (name == names.cend())
        return std::nullopt;
    return IAnimeAccount::Entry{name->first, value[u"progress"].toInt()};
}

QString randomText(int length)
{
    static const QString characters = QStringLiteral("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789");
    QString text;
    for (int i = 0; i < length; ++i)
        text += characters.at(QRandomGenerator::system()->bounded(int(characters.size())));
    return text;
}

} // namespace

AniListAccount::AniListAccount(AniListClient &client, ISecretStore &secrets, QString clientId, QObject *parent)
    : IAnimeAccount(parent), m_client(client), m_secrets(secrets), m_needsClientId(clientId.isEmpty()), m_clientId(std::move(clientId)), m_server(new QTcpServer(this))
{
    if (m_clientId.isEmpty())
        m_clientId = secrets.read(kClientIdKey).value;
    m_token = secrets.read(kTokenKey).value;
    connect(m_server, &QTcpServer::newConnection, this, &AniListAccount::acceptBrowser);
    m_signInTimeout.setSingleShot(true);
    m_signInTimeout.setInterval(5min);
    connect(&m_signInTimeout, &QTimer::timeout, this, &AniListAccount::cancelSignIn);
}

void AniListAccount::setClientId(const QString &clientId)
{
    const QString trimmed = clientId.trimmed();
    if (trimmed == m_clientId)
        return;
    signOut();
    m_clientId = trimmed;
    if (trimmed.isEmpty())
        m_secrets.remove(kClientIdKey);
    else
        m_secrets.write(kClientIdKey, trimmed);
}

bool AniListAccount::isSigningIn() const
{
    return m_server->isListening();
}

void AniListAccount::signIn()
{
    if (m_clientId.isEmpty())
        return emit problem(tr("Enter the ID of your AniList app first."));
    if (!isSigningIn() && !m_server->listen(QHostAddress::LocalHost, kPort))
        return emit problem(tr("Port %1 is in use by another program, so the sign-in cannot return here.").arg(kPort));
    m_state = randomText(32);
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("client_id"), m_clientId);
    query.addQueryItem(QStringLiteral("response_type"), QStringLiteral("token"));
    query.addQueryItem(QStringLiteral("state"), m_state);
    QUrl url(QStringLiteral("https://anilist.co/api/v2/oauth/authorize"));
    url.setQuery(query);
    m_signInTimeout.start();
    emit signingInChanged();
    emit browserRequested(url);
}

void AniListAccount::cancelSignIn()
{
    stopListening();
}

void AniListAccount::stopListening()
{
    m_signInTimeout.stop();
    m_state.clear();
    if (!m_server->isListening())
        return;
    m_server->close();
    emit signingInChanged();
}

void AniListAccount::signOut()
{
    if (m_token.isEmpty())
        return;
    m_token.clear();
    m_userId = 0;
    m_userName.clear();
    m_secrets.remove(kTokenKey);
    emit sessionChanged();
}

void AniListAccount::acceptBrowser()
{
    while (QTcpSocket *socket = m_server->nextPendingConnection()) {
        connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
        connect(socket, &QTcpSocket::readyRead, this, [this, socket, request = QByteArray()]() mutable {
            request += socket->readAll();
            const qsizetype end = request.indexOf("\r\n\r\n");
            if (request.size() > kLargestRequest)
                return socket->abort();
            if (end < 0)
                return;
            qsizetype length = 0;
            for (const QByteArray &line : request.first(end).split('\n')) {
                if (line.toLower().startsWith("content-length:"))
                    length = line.mid(15).trimmed().toLongLong();
            }
            if (request.size() >= end + 4 + length)
                answerBrowser(socket, std::exchange(request, {}));
        });
    }
}

void AniListAccount::answerBrowser(QTcpSocket *socket, const QByteArray &request)
{
    const auto answer = [socket](const QByteArray &status, const QByteArray &body) {
        socket->write("HTTP/1.1 " + status + "\r\nContent-Type: text/html; charset=utf-8\r\nCache-Control: no-store\r\n"
                      "Referrer-Policy: no-referrer\r\nConnection: close\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body);
        socket->disconnectFromHost();
    };
    const QList<QByteArray> line = request.first(request.indexOf("\r\n")).split(' ');
    const QString path = QUrl(QString::fromLatin1(line.value(1))).path();
    if (m_state.isEmpty() || (path != u"/callback" && path != u"/finish"))
        return answer("404 Not Found", {});
    if (line.value(0) == "GET" && path == u"/callback") {
        // The token is in the part of the address that only the browser sees.
        // Other websites cannot read the state here, so they cannot finish.
        const QString page = QStringLiteral(
            "<!doctype html><meta charset=\"utf-8\"><title>TempestPlayer</title>"
            "<body style=\"background:#080F11;color:#DCE4E5;font:16px sans-serif;padding:48px\"><h2 id=\"text\">%1</h2>"
            "<script>const part = location.hash.slice(1); history.replaceState(null, '', '/callback');"
            "const show = text => document.getElementById('text').textContent = text;"
            "fetch('/finish', { method: 'POST', body: 'page=%2&' + part })"
            ".then(answer => show(answer.ok ? '%3' : '%4')).catch(() => show('%4'));</script></body>");
        return answer("200 OK", page.arg(tr("Signing in..."), m_state, tr("Signed in to AniList. You can close this tab now."),
                                         tr("The sign-in did not work. You can close this tab and try again."))
                                    .toUtf8());
    }
    if (line.value(0) != "POST" || path != u"/finish")
        return answer("404 Not Found", {});
    const QByteArray form = request.mid(request.indexOf("\r\n\r\n") + 4);
    const QUrlQuery values(QString::fromLatin1(form));
    if (values.queryItemValue(QStringLiteral("page")) != m_state)
        return answer("403 Forbidden", {});
    const QString state = values.queryItemValue(QStringLiteral("state"));
    const bool isOurs = state.isEmpty() || state == m_state;
    const QString token = values.queryItemValue(QStringLiteral("access_token"), QUrl::FullyDecoded);
    if (token.isEmpty() || !isOurs) {
        answer("400 Bad Request", {});
        stopListening();
        return emit problem(tr("AniList did not allow the sign-in."));
    }
    answer("200 OK", {});
    stopListening();
    m_token = token;
    m_userId = 0;
    if (m_secrets.write(kTokenKey, token) != SecretStatus::Ok)
        emit problem(tr("The sign-in could not be kept and ends with the program."));
    emit sessionChanged();
}

void AniListAccount::ask(const QString &query, const QJsonObject &variables, bool urgent, std::function<void(const QJsonValue &)> done)
{
    m_client.ask(
        query, variables,
        [this, token = m_token, done = std::move(done)](const AniListClient::Answer &answer) {
            if (token != m_token)
                return done({}); // Signed out, or somebody else signed in.
            if (answer.data.isObject())
                return done(answer.data);
            if (answer.status == 401 || answer.error.contains(QStringLiteral("invalid token"), Qt::CaseInsensitive)) {
                signOut();
                emit problem(tr("The AniList sign-in has expired. Please sign in again."));
            } else if (answer.status == 0) {
                emit problem(tr("AniList cannot be reached."));
            } else {
                emit problem(tr("AniList refused a request: %1").arg(answer.error.isEmpty() ? QString::number(answer.status) : answer.error));
            }
            done({});
        },
        m_token, urgent);
}

void AniListAccount::loadList(ListDone done)
{
    if (m_token.isEmpty())
        return done(std::nullopt);
    if (m_userId > 0)
        return askForList(std::move(done));
    ask(QStringLiteral("query{Viewer{id name}}"), {}, true, [this, done = std::move(done)](const QJsonValue &data) {
        m_userId = data[u"Viewer"][u"id"].toInt();
        m_userName = data[u"Viewer"][u"name"].toString();
        m_userId > 0 ? askForList(done) : done(std::nullopt);
    });
}

void AniListAccount::askForList(ListDone done)
{
    ask(QStringLiteral("query($user:Int){MediaListCollection(userId:$user,type:ANIME){lists{entries{mediaId status progress}}}}"),
        {{QStringLiteral("user"), m_userId}}, true, [this, done = std::move(done)](const QJsonValue &data) {
            const QJsonValue lists = data[u"MediaListCollection"][u"lists"];
            if (!lists.isArray())
                return done(std::nullopt);
            List result{.userName = m_userName, .entries = {}};
            // The user's own lists can hold what the others leave out.
            for (const QJsonValue &list : lists.toArray()) {
                for (const QJsonValue &value : list[u"entries"].toArray()) {
                    if (const std::optional<Entry> entry = entryOf(value))
                        result.entries.insert(value[u"mediaId"].toInt(), *entry);
                }
            }
            done(result);
        });
}

void AniListAccount::save(int id, const Change &change, SaveDone done)
{
    if (m_token.isEmpty())
        return done(std::nullopt);
    QJsonObject variables{{QStringLiteral("id"), id}};
    if (change.progress)
        variables.insert(QStringLiteral("progress"), *change.progress);
    if (change.status) {
        const auto &names = statusNames();
        variables.insert(QStringLiteral("status"), std::ranges::find(names, *change.status, &std::pair<Status, QString>::first)->second);
    }
    ask(QStringLiteral("mutation($id:Int,$status:MediaListStatus,$progress:Int){"
                       "SaveMediaListEntry(mediaId:$id,status:$status,progress:$progress){mediaId status progress}}"),
        variables, true, [done = std::move(done)](const QJsonValue &data) { done(entryOf(data[u"SaveMediaListEntry"])); });
}

} // namespace tempest
