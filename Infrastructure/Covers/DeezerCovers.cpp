#include "DeezerCovers.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>

namespace tempest {
namespace {

QString firstArtist(const QString &artists)
{
    return artists.section(QStringLiteral(", "), 0, 0);
}

/// Only letters and digits, so that "Song (Live)" and "song - live" are equal.
QString plain(const QString &text)
{
    QString result;
    const QString folded = text.normalized(QString::NormalizationForm_KC).toCaseFolded();
    for (const QChar c : folded) {
        if (c.isLetterOrNumber() || c.isSurrogate())
            result += c;
    }
    // Some titles are only signs, such as "÷".
    return result.isEmpty() ? folded.trimmed() : result;
}

/// One may go on, for example with "feat. somebody".
bool sameStart(const QString &a, const QString &b)
{
    return !a.isEmpty() && !b.isEmpty() && (a.startsWith(b) || b.startsWith(a));
}

} // namespace

DeezerCovers::DeezerCovers(ICoverFinder &next, QObject *parent)
    : DeezerCovers(next, QUrl(QStringLiteral("https://api.deezer.com/search")), parent)
{
}

DeezerCovers::DeezerCovers(ICoverFinder &next, QUrl search, QObject *parent)
    : QObject(parent), m_next(next), m_search(std::move(search)), m_network(new QNetworkAccessManager(this))
{
}

void DeezerCovers::find(const Song &song, Done done)
{
    const int id = ++m_id;
    QUrl url = m_search;
    url.setQuery(QStringLiteral("limit=10&q=")
                 + QString::fromLatin1(QUrl::toPercentEncoding(firstArtist(song.artist) + u' ' + song.title)));
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("TempestPlayer/%1").arg(QCoreApplication::applicationVersion()));
    request.setTransferTimeout(10'000);
    QNetworkReply *reply = m_network->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, id, song, done = std::move(done)] {
        reply->deleteLater();
        if (id != m_id)
            return;
        QList<Match> matches;
        for (const QJsonValue &row : QJsonDocument::fromJson(reply->readAll()).object().value(u"data").toArray()) {
            matches.append({row[u"artist"][u"name"].toString(), row[u"title"].toString(), row[u"album"][u"title"].toString(),
                            row[u"album"][u"cover_big"].toString()});
        }
        if (const QString picture = pictureFor(song, matches); !picture.isEmpty())
            return done(picture);
        m_next.find(song, [this, id, done](const std::optional<QString> &address) {
            if (id == m_id)
                done(address);
        });
    });
}

QString DeezerCovers::pictureFor(const Song &song, const QList<Match> &matches)
{
    const QString artist = plain(firstArtist(song.artist));
    const QString title = plain(song.title);
    const QString album = plain(song.album);
    QString best;
    for (const Match &match : matches) {
        const QUrl address(match.picture);
        if (address.scheme() != u"https" || !sameStart(artist, plain(match.artist)) || !sameStart(title, plain(match.title)))
            continue;
        if (!album.isEmpty() && plain(match.album) == album)
            return match.picture;
        if (best.isEmpty())
            best = match.picture;
    }
    return best;
}

} // namespace tempest
