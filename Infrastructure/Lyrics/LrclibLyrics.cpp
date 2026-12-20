#include "LrclibLyrics.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSaveFile>

namespace tempest {
namespace {

constexpr qint64 kLargestAnswer = 4 * 1024 * 1024;
constexpr int kDaysUntilAskedAgain = 30; ///< If there were no lyrics.
constexpr double kSecondsApart = 3;

QString firstArtist(const QString &artists)
{
    return artists.section(QStringLiteral(", "), 0, 0);
}

/// Without "(feat. somebody)", which is spelled in many ways.
QString mainTitle(const QString &title)
{
    static const QRegularExpression guests(QStringLiteral("\\s*[(\\[](?:feat|ft|with)\\b[^)\\]]*[)\\]]|\\s+(?:feat|ft)\\. .*$"),
                                           QRegularExpression::CaseInsensitiveOption);
    const QString result = QString(title).remove(guests).trimmed();
    return result.isEmpty() ? title : result;
}

/// Only letters and digits.
QString plain(const QString &text)
{
    QString result;
    const QString folded = text.normalized(QString::NormalizationForm_KC).toCaseFolded();
    for (const QChar c : folded) {
        if (c.isLetterOrNumber() || c.isSurrogate())
            result += c;
    }
    return result.isEmpty() ? folded.trimmed() : result;
}

} // namespace

LrclibLyrics::LrclibLyrics(Options options, QObject *parent)
    : QObject(parent), m_options(std::move(options)), m_network(new QNetworkAccessManager(this))
{
    m_delay.setSingleShot(true);
    m_delay.setInterval(m_options.delayMs);
    connect(&m_delay, &QTimer::timeout, this, &LrclibLyrics::askExactly);
}

QString LrclibLyrics::fileFor(const Song &song) const
{
    if (m_options.folder.isEmpty())
        return {};
    const QString key = QStringList{song.artist, song.album, song.title, QString::number(song.durationMs / 1000)}.join(QChar(u'\n'));
    return QDir(m_options.folder).filePath(
        QString::fromLatin1(QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Sha1).toHex()) + QStringLiteral(".lrc"));
}

void LrclibLyrics::find(const Song &song, Done done)
{
    cancel();
    m_song = song;
    m_done = std::move(done);

    QFile file(fileFor(song));
    const bool isOld = file.size() == 0
        && QFileInfo(file).lastModified().daysTo(QDateTime::currentDateTime()) >= kDaysUntilAskedAgain;
    if (!file.fileName().isEmpty() && !isOld && file.open(QIODevice::ReadOnly)) {
        const Done answer = std::exchange(m_done, {});
        return answer(QString::fromUtf8(file.readAll()));
    }
    if (!m_pause.hasExpired())
        return fail();
    m_delay.start();
}

void LrclibLyrics::cancel()
{
    m_delay.stop();
    m_done = {};
    if (QNetworkReply *reply = std::exchange(m_reply, nullptr)) {
        reply->disconnect(this);
        reply->abort();
        reply->deleteLater();
    }
}

void LrclibLyrics::ask(const QString &path, const QList<std::pair<QString, QString>> &query,
                       std::function<void(int, const QByteArray &)> answered)
{
    QStringList parts;
    for (const auto &[name, value] : query)
        parts.append(name + u'=' + QString::fromLatin1(QUrl::toPercentEncoding(value)));
    QUrl url = m_options.address.resolved(QUrl(path));
    url.setQuery(parts.join(u'&'));
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("TempestPlayer/%1").arg(QCoreApplication::applicationVersion()));
    request.setTransferTimeout(15'000);
    m_reply = m_network->get(request);
    connect(m_reply, &QNetworkReply::downloadProgress, this, [reply = m_reply](qint64 received) {
        if (received > kLargestAnswer)
            reply->abort();
    });
    connect(m_reply, &QNetworkReply::finished, this, [this, reply = m_reply, answered = std::move(answered)] {
        m_reply = nullptr;
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 429 || status == 503)
            m_pause.setRemainingTime(std::chrono::seconds(qBound(30, reply->rawHeader("Retry-After").toInt(), 3600)));
        const bool isComplete = reply->error() == QNetworkReply::NoError || status == 404;
        answered(isComplete ? status : 0, reply->readAll());
    });
}

void LrclibLyrics::askExactly()
{
    QList<std::pair<QString, QString>> query{{QStringLiteral("track_name"), m_song.title}, {QStringLiteral("artist_name"), m_song.artist}};
    if (!m_song.album.isEmpty())
        query.append({QStringLiteral("album_name"), m_song.album});
    if (const qint64 seconds = qRound64(m_song.durationMs / 1000.0); seconds >= 1 && seconds <= 3600)
        query.append({QStringLiteral("duration"), QString::number(seconds)});
    ask(QStringLiteral("get"), query, [this](int status, const QByteArray &body) {
        if (status == 404)
            return search();
        if (status != 200)
            return fail();
        const QJsonObject record = QJsonDocument::fromJson(body).object();
        const QString timed = record[u"syncedLyrics"].toString();
        const QString words = timed.isEmpty() ? record[u"plainLyrics"].toString() : timed;
        // Somebody else may have added the words that this record lacks.
        if (words.isEmpty() && !record[u"instrumental"].toBool())
            return search();
        settle(words);
    });
}

void LrclibLyrics::search()
{
    ask(QStringLiteral("search"), {{QStringLiteral("track_name"), mainTitle(m_song.title)},
                                   {QStringLiteral("artist_name"), firstArtist(m_song.artist)}},
        [this](int status, const QByteArray &body) {
            if (status != 200 && status != 404)
                return fail();
            settle(lyricsFor(m_song, QJsonDocument::fromJson(body).array()));
        });
}

QString LrclibLyrics::lyricsFor(const Song &song, const QJsonArray &records)
{
    const QString title = plain(mainTitle(song.title));
    const QString artist = plain(firstArtist(song.artist));
    QString words;
    for (const QJsonValue &record : records) {
        const double seconds = record[u"duration"].toDouble();
        if (song.durationMs > 0 && qAbs(seconds - song.durationMs / 1000.0) > kSecondsApart)
            continue; // Another version, whose times do not fit.
        if (plain(mainTitle(record[u"trackName"].toString())) != title || !plain(record[u"artistName"].toString()).contains(artist))
            continue;
        if (const QString timed = record[u"syncedLyrics"].toString(); !timed.isEmpty())
            return timed;
        if (words.isEmpty())
            words = record[u"plainLyrics"].toString();
    }
    return words;
}

void LrclibLyrics::settle(const QString &lyrics)
{
    if (const QString path = fileFor(m_song); !path.isEmpty()) {
        QDir().mkpath(m_options.folder);
        QSaveFile file(path);
        if (file.open(QIODevice::WriteOnly)) {
            file.write(lyrics.toUtf8());
            file.commit();
        }
    }
    if (const Done done = std::exchange(m_done, {}))
        done(lyrics);
}

void LrclibLyrics::fail()
{
    if (const Done done = std::exchange(m_done, {}))
        done(std::nullopt);
}

} // namespace tempest
