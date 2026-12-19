#include "Playback/Chapters.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

namespace tempest {
namespace {

constexpr qsizetype kFewestChapters = 3;

qint64 readTime(const QString &text)
{
    qint64 seconds = 0;
    for (const QString &part : text.split(u':'))
        seconds = seconds * 60 + part.toLongLong();
    return seconds * 1000;
}

/// Both rules come from YouTube.
QList<Chapter> checked(const QList<Chapter> &chapters)
{
    if (chapters.size() < kFewestChapters || chapters.constFirst().startMs != 0)
        return {};
    for (qsizetype i = 1; i < chapters.size(); ++i) {
        if (chapters.at(i).startMs <= chapters.at(i - 1).startMs)
            return {};
    }
    return chapters;
}

} // namespace

QList<Chapter> chaptersFromDescription(const QString &text)
{
    static const QString time = QStringLiteral("[\\[(]?((?:\\d{1,2}:)?\\d{1,2}:\\d{2})[\\])]?");
    static const QString separator = QStringLiteral("[\\s\\-–—:|.]*");
    static const QRegularExpression timeFirst(u'^' + time + separator + QStringLiteral("(\\S.*)$"));
    static const QRegularExpression timeLast(QStringLiteral("^(.*?\\S)\\s*[\\-–—:|]?\\s+") + time + u'$');
    QList<Chapter> chapters;
    for (const QString &rawLine : text.split(u'\n')) {
        const QString line = rawLine.trimmed();
        if (const QRegularExpressionMatch match = timeFirst.match(line); match.hasMatch())
            chapters.append({match.captured(2).trimmed(), readTime(match.captured(1))});
        else if (const QRegularExpressionMatch last = timeLast.match(line); last.hasMatch())
            chapters.append({last.captured(1).trimmed(), readTime(last.captured(2))});
    }
    return checked(chapters);
}

QList<Chapter> chaptersFromInfoJson(const QByteArray &json)
{
    QList<Chapter> chapters;
    const QJsonArray list = QJsonDocument::fromJson(json).object().value(u"chapters").toArray();
    for (const QJsonValue &entry : list) {
        const QJsonObject chapter = entry.toObject();
        chapters.append({chapter.value(u"title").toString().trimmed(),
                         qRound64(chapter.value(u"start_time").toDouble() * 1000)});
    }
    // yt-dlp's list may also come from YouTube's own chapter data, which can
    // have fewer entries; only the order matters then.
    if (chapters.isEmpty() || chapters.constFirst().startMs != 0)
        return {};
    for (qsizetype i = 1; i < chapters.size(); ++i) {
        if (chapters.at(i).startMs <= chapters.at(i - 1).startMs)
            return {};
    }
    return chapters;
}

} // namespace tempest
