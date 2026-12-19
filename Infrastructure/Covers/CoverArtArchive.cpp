#include "CoverArtArchive.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTimer>
#include <QUrlQuery>

namespace tempest {
namespace {

constexpr int kMostPictures = 3;
constexpr int kMostRetries = 4;

QString quoted(QString text)
{
    text.replace(u'\\', QStringLiteral("\\\\")).replace(u'"', QStringLiteral("\\\""));
    return u'"' + text + u'"';
}

int statusOf(const QNetworkReply *reply)
{
    return reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
}

} // namespace

CoverArtArchive::CoverArtArchive(QObject *parent) : CoverArtArchive(Endpoints{}, 1100, parent) {}

CoverArtArchive::CoverArtArchive(Endpoints endpoints, int msBetweenSearches, QObject *parent)
    : QObject(parent), m_endpoints(std::move(endpoints)), m_msBetween(msBetweenSearches),
      m_network(new QNetworkAccessManager(this))
{
}

void CoverArtArchive::find(const Song &song, Done done)
{
    const int id = ++m_id;
    m_done = std::move(done);
    m_retries = 0;
    m_queries.clear();
    m_groups.clear();
    // Several artists are shown as "A, B"; albums often name only the first.
    const QString first = song.artist.section(QStringLiteral(", "), 0, 0);
    const auto add = [this](const QString &release, const QString &artist) {
        const bool known = std::ranges::any_of(m_queries, [&](const Query &query) {
            return query.release == release && query.artist == artist;
        });
        if (!release.isEmpty() && !artist.isEmpty() && !known)
            m_queries.append({release, artist});
    };
    add(song.album, song.artist);
    add(song.album, first);
    add(song.title, first); // A single.
    search(id);
}

void CoverArtArchive::search(int id)
{
    if (id != m_id)
        return;
    if (m_queries.isEmpty())
        return answer(id, QString());
    if (const qint64 wait = m_sinceSearch.isValid() ? m_msBetween - m_sinceSearch.elapsed() : 0; wait > 0) {
        QTimer::singleShot(int(wait), this, [this, id] { search(id); });
        return;
    }
    m_sinceSearch.start();
    const Query query = m_queries.takeFirst();
    const QString text = QStringLiteral("release:%1 AND artist:%2").arg(quoted(query.release), quoted(query.artist));
    QUrl url = m_endpoints.search;
    url.setQuery(QStringLiteral("fmt=json&limit=10&query=") + QString::fromLatin1(QUrl::toPercentEncoding(text)));
    QNetworkReply *reply = m_network->get(request(url));
    connect(reply, &QNetworkReply::finished, this, [this, reply, id, query] {
        reply->deleteLater();
        if (id != m_id)
            return;
        // MusicBrainz is often busy for a moment.
        if (statusOf(reply) == 503 && m_retries < kMostRetries) {
            m_queries.prepend(query);
            QTimer::singleShot(++m_retries * 2 * m_msBetween, this, [this, id] { search(id); });
            return;
        }
        if (statusOf(reply) != 200)
            return answer(id, std::nullopt);
        const QJsonArray releases = QJsonDocument::fromJson(reply->readAll()).object().value(u"releases").toArray();
        for (const QJsonValue &release : releases) {
            const QString group = release[u"release-group"][u"id"].toString();
            if (!group.isEmpty() && !m_groups.contains(group) && m_groups.size() < kMostPictures)
                m_groups.append(group);
        }
        tryPicture(id);
    });
}

void CoverArtArchive::tryPicture(int id)
{
    if (m_groups.isEmpty())
        return search(id);
    const QString address = m_endpoints.pictures + QStringLiteral("release-group/") + m_groups.takeFirst() + QStringLiteral("/front-250");
    QNetworkRequest head = request(QUrl(address));
    // A redirect to the picture says that there is one.
    head.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    QNetworkReply *reply = m_network->head(head);
    connect(reply, &QNetworkReply::finished, this, [this, reply, id, address] {
        reply->deleteLater();
        if (id != m_id)
            return;
        const int status = statusOf(reply);
        if (status >= 200 && status < 400)
            answer(id, address);
        else if (status == 404)
            tryPicture(id);
        else
            answer(id, std::nullopt);
    });
}

void CoverArtArchive::answer(int id, const std::optional<QString> &address)
{
    if (id != m_id || !m_done)
        return;
    std::exchange(m_done, nullptr)(address);
}

QNetworkRequest CoverArtArchive::request(const QUrl &url) const
{
    QNetworkRequest request(url);
    // MusicBrainz turns programs away that do not say what they are.
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("TempestPlayer/%1").arg(QCoreApplication::applicationVersion()));
    request.setTransferTimeout(15'000);
    return request;
}

} // namespace tempest
