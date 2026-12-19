#include "Playback/YouTubeLink.h"

#include <QRegularExpression>
#include <QStringList>
#include <QUrlQuery>

namespace tempest {
namespace {

/// Understands "90", "90s" and "1h2m3s".
qint64 readTime(const QString &text)
{
    static const QRegularExpression pattern(QStringLiteral("^(?:(\\d{1,3})h)?(?:(\\d{1,4})m)?(?:(\\d{1,6})s?)?$"));
    const QRegularExpressionMatch match = pattern.match(text);
    return ((match.captured(1).toLongLong() * 60 + match.captured(2).toLongLong()) * 60 + match.captured(3).toLongLong())
         * 1000;
}

/// The IDs end up inside a web page, so nothing else may get through.
QString checked(const QString &id, const QString &length)
{
    const QRegularExpression pattern(QStringLiteral("^[A-Za-z0-9_-]{%1}$").arg(length));
    return pattern.match(id).hasMatch() ? id : QString();
}

} // namespace

std::optional<YouTubeLink> YouTubeLink::parse(const QUrl &address)
{
    if (address.scheme() != u"https" && address.scheme() != u"http")
        return std::nullopt;
    const QString host = address.host().toLower();
    const QStringList path = address.path().split(u'/', Qt::SkipEmptyParts);
    const QUrlQuery query(address);

    QString videoId;
    if (host == u"youtu.be") {
        videoId = path.value(0);
    } else if (host == u"youtube.com" || host.endsWith(u".youtube.com") || host == u"www.youtube-nocookie.com") {
        static const QStringList folders{QStringLiteral("shorts"), QStringLiteral("live"), QStringLiteral("embed"),
                                         QStringLiteral("v")};
        videoId = path.value(0) == u"watch" ? query.queryItemValue(QStringLiteral("v"))
                : folders.contains(path.value(0)) ? path.value(1) : QString();
    } else {
        return std::nullopt;
    }

    YouTubeLink link;
    link.videoId = checked(videoId, QStringLiteral("11"));
    link.listId = checked(query.queryItemValue(QStringLiteral("list")), QStringLiteral("2,64"));
    if (link.videoId.isEmpty() && (link.listId.isEmpty() || path.value(0) != u"playlist"))
        return std::nullopt;
    const QString time = query.queryItemValue(QStringLiteral("t"));
    link.startMs = readTime(time.isEmpty() ? query.queryItemValue(QStringLiteral("start")) : time);
    return link;
}

QUrl YouTubeLink::address() const
{
    QUrl url(videoId.isEmpty() ? QStringLiteral("https://www.youtube.com/playlist")
                               : QStringLiteral("https://www.youtube.com/watch"));
    QUrlQuery query;
    if (!videoId.isEmpty())
        query.addQueryItem(QStringLiteral("v"), videoId);
    if (!listId.isEmpty())
        query.addQueryItem(QStringLiteral("list"), listId);
    url.setQuery(query);
    return url;
}

} // namespace tempest
