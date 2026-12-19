#include "SpotifyApi.h"

#include "SpotifyAuth.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTimer>

#include <memory>

namespace tempest {

SpotifyApi::SpotifyApi(SpotifyAuth &auth, QNetworkAccessManager &network, QUrl base, QObject *parent)
    : QObject(parent), m_auth(auth), m_network(network), m_base(std::move(base))
{
}

void SpotifyApi::get(const QString &path, Done done)
{
    send("GET", path, {}, std::move(done));
}

void SpotifyApi::send(const QByteArray &verb, const QString &path, const QJsonDocument &body, Done done)
{
    const QUrl url = path.startsWith(u"https://") || path.startsWith(u"http://") ? QUrl(path) : m_base.resolved(QUrl(path));
    // Only Spotify gets the token.
    if (url.host() != m_base.host() || url.port() != m_base.port()) {
        if (done)
            done({});
        return;
    }
    call(verb, url, body, std::move(done), 0);
}

void SpotifyApi::call(const QByteArray &verb, const QUrl &url, const QJsonDocument &body, Done done, int attempt)
{
    m_auth.withToken([=, this](const QString &token) {
        if (token.isEmpty()) {
            if (done)
                done({.status = 401, .json = {}, .reason = QStringLiteral("NO_SESSION")});
            return;
        }
        QNetworkRequest request(url);
        request.setRawHeader("Authorization", "Bearer " + token.toLatin1());
        QByteArray data;
        if (!body.isNull()) {
            request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
            data = body.toJson(QJsonDocument::Compact);
        }
        QNetworkReply *reply = m_network.sendCustomRequest(request, verb, data);
        connect(reply, &QNetworkReply::finished, this, [=, this] {
            reply->deleteLater();
            Answer answer{.status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(),
                          .json = QJsonDocument::fromJson(reply->readAll()),
                          .reason = {}};
            const QJsonValue error = answer.json.object().value(u"error");
            answer.reason = error.isObject() ? error.toObject().value(u"reason").toString() : QString();
            if (answer.status == 401 && attempt == 0) {
                m_auth.tokenRejected();
                return call(verb, url, body, done, attempt + 1);
            }
            // A short wait is fine; running out of quota is not worth retrying.
            if (answer.status == 429 && answer.reason != u"QUOTA_EXCEEDED" && attempt < 2) {
                const int seconds = std::clamp(reply->rawHeader("Retry-After").toInt(), 1, 30);
                QTimer::singleShot(seconds * 1000, this, [=, this] { call(verb, url, body, done, attempt + 1); });
                return;
            }
            if (!answer.ok() && answer.status != 404)
                emit failed(answer);
            if (done)
                done(answer);
        });
    });
}

void SpotifyApi::getAll(const QString &path, const QString &listKey, int limit,
                        std::function<void(const QJsonArray &items)> done)
{
    auto items = std::make_shared<QJsonArray>();
    auto next = std::make_shared<std::function<void(const QString &)>>();
    *next = [=, this](const QString &page) {
        get(page, [=](const Answer &answer) {
            QJsonObject list = answer.json.object();
            if (!listKey.isEmpty())
                list = list.value(listKey).toObject();
            for (const QJsonValue &item : list.value(u"items").toArray())
                items->append(item);
            const QString following = list.value(u"next").toString();
            if (answer.ok() && !following.isEmpty() && items->size() < limit) {
                (*next)(following);
            } else {
                done(*items);
                *next = nullptr; // Ends the cycle that keeps it alive.
            }
        });
    };
    (*next)(path);
}

} // namespace tempest
