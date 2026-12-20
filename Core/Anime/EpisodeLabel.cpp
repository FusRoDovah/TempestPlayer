#include "EpisodeLabel.h"

#include <QRegularExpression>

namespace tempest {

EpisodeLabel readEpisodeLabel(const QString &text)
{
    static const auto ignoreCase = QRegularExpression::CaseInsensitiveOption;
    static const QRegularExpression special(QStringLiteral(R"(^\W*(?:special|sp\b|ova|oad|movie|film|recap|trailer|preview|pv\b))"), ignoreCase);
    static const QRegularExpression season(QStringLiteral(R"((?<![^\W\d_])(?:season|staffel|s)\s*(\d{1,2})(?!\d))"), ignoreCase);
    static const QRegularExpression named(
        QStringLiteral(R"((?<!\p{L})(?:episode|episodio|\x{00e9}pisode|folge|eps?|e)[.:]?\s*#?(\d{1,4})(?!\d|[.,-]\d))"),
        ignoreCase | QRegularExpression::UseUnicodePropertiesOption);
    static const QRegularExpression japanese(QStringLiteral(R"(\x{7b2c}\s*(\d{1,4})\s*\x{8a71})"));
    static const QRegularExpression bare(QStringLiteral(R"(^\s*#?(\d{1,4})\s*(?:$|[:\x{2013}|]|\.\s|-\s))"));

    EpisodeLabel result;
    if (special.match(text).hasMatch())
        return result;
    for (const QRegularExpression *pattern : {&named, &japanese, &bare}) {
        if (const auto match = pattern->match(text); match.hasMatch()) {
            result.number = match.captured(1).toInt();
            if (const auto before = season.match(text); before.hasMatch() && before.capturedStart() < match.capturedStart())
                result.season = before.captured(1).toInt();
            break;
        }
    }
    return result;
}

QString withoutDubNote(const QString &title)
{
    static const QRegularExpression note(QStringLiteral(R"(\s*[(\[]\s*(?:(?:english|german)\s+)?(?:dub|dubbed|sub|subbed|uncensored|uncut)\s*[)\]]\s*$)"),
                                         QRegularExpression::CaseInsensitiveOption);
    return QString(title).remove(note);
}

} // namespace tempest
