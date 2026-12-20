#include "Lyrics/Lyrics.h"

#include <QRegularExpression>
#include <QStringDecoder>

#include <algorithm>

namespace tempest {
namespace {

constexpr qsizetype kMostLines = 5000;

qint64 milliseconds(const QRegularExpressionMatch &time)
{
    const QString fraction = time.captured(3).leftJustified(3, u'0');
    return (time.captured(1).toLongLong() * 60 + time.captured(2).toLongLong()) * 1000 + fraction.toLongLong();
}

/// Without empty lines at the ends, and with at most one between two verses.
QList<LyricLine> tidy(const QList<LyricLine> &lines)
{
    QList<LyricLine> result;
    for (const LyricLine &line : lines) {
        if (line.text.isEmpty() && (result.isEmpty() || result.constLast().text.isEmpty()))
            continue;
        result.append(line);
    }
    while (!result.isEmpty() && result.constLast().text.isEmpty())
        result.removeLast();
    return result;
}

} // namespace

QList<LyricLine> parseLyrics(const QString &text)
{
    static const QRegularExpression lineEnd(QStringLiteral("\\r\\n|\\r|\\n"));
    static const QRegularExpression time(QStringLiteral("\\G\\s*\\[(\\d{1,3}):(\\d{1,2})(?:[.:](\\d{1,3}))?\\]"));
    static const QRegularExpression wordTime(QStringLiteral("<\\d{1,3}:\\d{1,2}(?:[.:]\\d{1,3})?>"));
    static const QRegularExpression tag(QStringLiteral("^\\s*\\[([a-zA-Z#]+):([^\\]]*)\\]\\s*$"));

    QList<LyricLine> timed;
    QList<LyricLine> plain;
    qint64 offset = 0;
    for (QString line : text.split(lineEnd)) {
        line.remove(QChar::Null);
        if (timed.size() >= kMostLines || plain.size() >= kMostLines)
            break;
        if (const auto match = tag.match(line); match.hasMatch()) {
            if (match.captured(1).compare(u"offset", Qt::CaseInsensitive) == 0)
                offset = match.captured(2).trimmed().toLongLong();
            continue;
        }
        QList<qint64> starts;
        qsizetype end = 0;
        for (auto match = time.match(line); match.hasMatch(); match = time.match(line, end)) {
            starts.append(milliseconds(match));
            end = match.capturedEnd();
        }
        const QString words = line.sliced(end).remove(wordTime).simplified();
        if (starts.isEmpty())
            plain.append({-1, words});
        for (const qint64 start : std::as_const(starts))
            timed.append({start, words});
    }
    if (timed.isEmpty())
        return tidy(plain);

    std::ranges::stable_sort(timed, {}, &LyricLine::startMs);
    QList<LyricLine> merged;
    for (LyricLine &line : timed) {
        // A positive offset means that the words come earlier.
        line.startMs = std::max<qint64>(0, line.startMs - offset);
        if (merged.isEmpty() || merged.constLast().startMs != line.startMs)
            merged.append(line);
        else if (merged.constLast().text.isEmpty())
            merged.last().text = line.text;
        else if (!line.text.isEmpty())
            merged.last().text += u'\n' + line.text;
    }
    return tidy(merged);
}

QString decodeLyrics(const QByteArray &bytes)
{
    if (const auto encoding = QStringConverter::encodingForData(bytes))
        return QStringDecoder(*encoding).decode(bytes);
    QStringDecoder utf8(QStringConverter::Utf8, QStringConverter::Flag::Stateless);
    const QString text = utf8.decode(bytes);
    return utf8.hasError() ? QString(QStringDecoder(QStringConverter::System).decode(bytes)) : text;
}

} // namespace tempest
