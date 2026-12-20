#include "VideoName.h"

#include <QRegularExpression>
#include <QStringList>

#include <algorithm>
#include <optional>

namespace tempest {
namespace {

QRegularExpression pattern(const QString &text)
{
    return QRegularExpression(text, QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
}

/// Words that only releases of films and series use.
const QString kSourceWords = QStringLiteral(
    R"(blu-?ray|bd-?rip|br-?rip|web[- ]?dl|web-?rip|hdtv|dvd-?rip|hd-?rip|remux)");
/// Where the title ends and the technical details begin.
const QRegularExpression &technicalWords()
{
    static const QRegularExpression words = pattern(
        QStringLiteral(R"((?<!\w)(?:%1|2160p|1440p|1080[pi]|720p|576p|480p|4k|uhd|x26[45]|h[ .]?26[45]|hevc|av1|xvid|divx|)"
                       R"((?:8|10)-?bit|hdr(?:10)?|aac|ac3|e-?ac-?3|flac|dts|ddp?\d|dual[- ]audio|multi[- ]subs?)(?!\w))").arg(kSourceWords));
    return words;
}

/// Files that come with a film or series but are neither.
bool isExtra(const QString &title)
{
    static const QRegularExpression extra = pattern(
        QStringLiteral(R"((?:^|[ -])(?:nc ?op|nc ?ed|creditless.*|trailer|teaser|sample|featurette|behind the scenes|pv) ?\d*[a-z]?$)"));
    return extra.match(title).hasMatch();
}

/// Turns the dots and underscores of "The.Big_Show" into spaces.
QString withSpaces(QString name)
{
    name.replace(u'_', u' ');
    if (name.count(u'.') > name.count(u' '))
        name.replace(u'.', u' ');
    return name.simplified();
}

QString trimmed(const QString &text)
{
    static const QRegularExpression edges(QStringLiteral(R"(^[\s\-–.,:~]+|[\s\-–,:~]+$)"));
    return QString(text).remove(edges).simplified();
}

/// Without brackets and everything from the technical details on.
QString cleaned(QString text)
{
    static const QRegularExpression brackets(QStringLiteral(R"(\[[^\]]*\]|\{[^}]*\})"));
    static const QRegularExpression emptyParentheses(QStringLiteral(R"(\(\s*\)|\(\s*$)"));
    text.replace(brackets, QStringLiteral(" "));
    if (const auto technical = technicalWords().match(text); technical.hasMatch())
        text.truncate(technical.capturedStart());
    return trimmed(text.remove(emptyParentheses));
}

struct SeasonFolder {
    int number = 0;
    QString series; ///< Empty if only the folder above says it.
};

std::optional<SeasonFolder> readSeasonFolder(const QString &folder)
{
    static const QRegularExpression season = pattern(QStringLiteral(R"(^(.*?)(?<!\w)(?:season|staffel|series|s) ?(\d{1,2})(?!\w))"));
    static const QRegularExpression specials = pattern(QStringLiteral(R"(^(?:specials?|ovas?)$)"));
    const QString name = withSpaces(folder);
    if (specials.match(name).hasMatch())
        return SeasonFolder{};
    if (const auto match = season.match(name); match.hasMatch())
        return SeasonFolder{match.captured(2).toInt(), cleaned(match.captured(1))};
    return std::nullopt;
}

/// Takes the season off a title such as "Show S2" or "Show 2nd Season".
void splitSeason(VideoName &name)
{
    static const QRegularExpression season = pattern(
        QStringLiteral(R"(^(.+?)[ \-]+(?:(?:season|staffel|s) ?(\d{1,2})|(\d{1,2})(?:st|nd|rd|th) season)$)"));
    const auto match = season.match(name.title);
    if (!match.hasMatch())
        return;
    name.title = trimmed(match.captured(1));
    name.season = (match.captured(2) + match.captured(3)).toInt();
    name.seasonStated = true;
}

bool isYear(const QString &number)
{
    return number.size() == 4 && (number.startsWith(u"19") || number.startsWith(u"20"));
}

std::optional<VideoName> readEpisode(const QString &name, bool fromGroup, const std::optional<SeasonFolder> &folder,
                                     const QString &folderTitle)
{
    VideoName result{.kind = VideoName::Kind::Episode};
    const auto use = [&](const QRegularExpressionMatch &match) {
        result.title = cleaned(match.captured(QStringLiteral("title")));
        result.episode = match.captured(QStringLiteral("episode")).toDouble();
        result.episodeTitle = cleaned(match.captured(QStringLiteral("rest")));
    };

    // These state the season and cannot mean much else.
    static const QRegularExpression stated[]{
        pattern(QStringLiteral(R"(^(?<title>.*?)(?<!\w)s(?<season>\d{1,2})[ .\-]*e(?<episode>\d{1,4})(?:-?e(?<last>\d{1,4})|-(?<last2>\d{1,3})(?![\dp]))?(?:v\d)?(?!\d)(?<rest>.*)$)")),
        pattern(QStringLiteral(R"(^(?<title>.*?)(?<!\w)(?:season|staffel) ?(?<season>\d{1,2})[ ,\-]*(?:episode|folge|ep) ?(?<episode>\d{1,4})(?!\d)(?<rest>.*)$)")),
        pattern(QStringLiteral(R"(^(?<title>.*?)(?<!\w)(?<season>\d{1,2})x(?<episode>\d{2,3})(?!\w)(?<rest>.*)$)")),
    };
    for (const QRegularExpression &expression : stated) {
        if (const auto match = expression.match(name); match.hasMatch()) {
            use(match);
            result.season = match.captured(QStringLiteral("season")).toInt();
            result.seasonStated = true;
            if (expression.namedCaptureGroups().contains(QStringLiteral("last"))) {
                const int last = (match.captured(QStringLiteral("last")) + match.captured(QStringLiteral("last2"))).toInt();
                result.lastEpisode = last > result.episode ? last : 0;
            }
            return result;
        }
    }

    const QString plain = cleaned(name);
    if (isExtra(plain))
        return std::nullopt;

    static const QRegularExpression word = pattern(
        QStringLiteral(R"(^(?<title>.*?)(?<!\w)(?:(?:episode|folge|ep\.?) ?|e(?=\d\d))(?<episode>\d{1,4}(?:\.\d)?)(?:v\d)?(?!\w)(?<rest>.*)$)"));
    static const QRegularExpression dashed = pattern(
        QStringLiteral(R"(^(?<title>.+?) - (?<episode>\d{2,4}(?:\.\d)?)(?:v\d)?(?<rest>| - .*| \(.*)$)"));
    static const QRegularExpression ending = pattern(
        QStringLiteral(R"(^(?<title>.+?) (?<episode>\d{2,3}(?:\.\d)?)(?:v\d)?(?<rest>)$)"));
    static const QRegularExpression leading = pattern(
        QStringLiteral(R"(^(?<title>)(?<episode>\d{1,3}(?:\.\d)?)(?:v\d)?(?<rest>|[ .\-].*)$)"));
    static const QRegularExpression numbered = pattern(
        QStringLiteral(R"(^(?<title>.+?)(?: -)? (?<episode>\d{1,3})(?<rest>| - .*)$)"));
    static const QRegularExpression releaseYear(QStringLiteral(R"(\((?:19|20)\d\d\))"));

    QRegularExpressionMatch match = word.match(plain);
    if (!match.hasMatch())
        match = dashed.match(plain);
    if (!match.hasMatch() && folder)
        match = leading.match(plain);
    if (!match.hasMatch() && (folder || fromGroup))
        match = ending.match(plain);
    if (!match.hasMatch()) {
        // "Show 2" alone could be a film, but not in a folder named "Show".
        match = numbered.match(plain);
        if (videoTitleKey(match.captured(QStringLiteral("title"))) != videoTitleKey(folderTitle))
            return std::nullopt;
    }
    if (!match.hasMatch() || isYear(match.captured(QStringLiteral("episode"))))
        return std::nullopt;
    // "Saga Episode 4 (1977)" is a film.
    if (!folder && match.captured(QStringLiteral("rest")).contains(releaseYear))
        return std::nullopt;
    use(match);
    splitSeason(result);
    return result;
}

std::optional<VideoName> readFilm(const QString &name, bool fromGroup, const QStringList &folders)
{
    static const QRegularExpression stated(QStringLiteral(R"(^(.+?) ?\(((?:19|20)\d\d)\))"));
    static const QRegularExpression bare(QStringLiteral(R"(^(.+) ((?:19|20)\d\d)(?!\w))"));
    static const QRegularExpression source = pattern(QStringLiteral(R"((?<!\w)(?:%1)(?!\w))").arg(kSourceWords));
    static const QRegularExpression filmFolder = pattern(QStringLiteral(R"(^(?:films?|movies?|filme|spielfilme)$)"));

    const QString plain = cleaned(name);
    if (plain.isEmpty() || isExtra(plain))
        return std::nullopt;
    const bool technical = technicalWords().match(name).hasMatch();
    const auto film = [](const QString &title, const QString &year) {
        return VideoName{.kind = VideoName::Kind::Film, .title = title, .year = year.toInt()};
    };

    if (const auto match = stated.match(name); match.hasMatch() && !cleaned(match.captured(1)).isEmpty())
        return film(cleaned(match.captured(1)), match.captured(2));
    if (const auto match = bare.match(plain); match.hasMatch() && technical)
        return film(trimmed(match.captured(1)), match.captured(2));
    if (!folders.isEmpty()) {
        const auto match = stated.match(withSpaces(folders.constLast()));
        const QString title = cleaned(match.captured(1));
        if (!title.isEmpty() && videoTitleKey(plain).startsWith(videoTitleKey(title)))
            return film(title, match.captured(2));
    }
    const bool inFilms = std::ranges::any_of(folders, [](const QString &folder) { return filmFolder.match(folder).hasMatch(); });
    if (inFilms || source.match(name).hasMatch() || (fromGroup && technical))
        return film(plain, {});
    return std::nullopt;
}

} // namespace

QString VideoName::episodeNumber() const
{
    const QString first = QString::number(episode, 'g', 6);
    return lastEpisode > 0 ? first + u'-' + QString::number(lastEpisode) : first;
}

QString VideoName::episodeLabel() const
{
    const QString number = u'E' + episodeNumber();
    return episodeTitle.isEmpty() ? number : number + QStringLiteral(" · ") + episodeTitle;
}

QString VideoName::label() const
{
    switch (kind) {
    case Kind::Other: return {};
    case Kind::Film: return year > 0 ? QStringLiteral("%1 (%2)").arg(title).arg(year) : title;
    case Kind::Episode: break;
    }
    return title + (seasonStated ? QStringLiteral(" S%1 ").arg(season) : QStringLiteral(" ")) + episodeLabel();
}

VideoName readVideoName(const QString &path)
{
    QStringList folders = path.split(u'/', Qt::SkipEmptyParts);
    if (folders.isEmpty())
        return {};
    QString name = folders.takeLast();
    if (const qsizetype dot = name.lastIndexOf(u'.'); dot > 0)
        name.truncate(dot);
    if (!folders.isEmpty() && folders.constFirst().endsWith(u':'))
        folders.removeFirst(); // The drive.

    static const QRegularExpression group(QStringLiteral(R"(^\s*\[[^\]]*\][ ._]*)"));
    const bool fromGroup = group.match(name).hasMatch();
    name = withSpaces(name.remove(group));

    const std::optional<SeasonFolder> season = folders.isEmpty() ? std::nullopt : readSeasonFolder(folders.constLast());
    const QString folderTitle = folders.isEmpty() ? QString() : cleaned(withSpaces(QString(folders.constLast()).remove(group)));
    std::optional<VideoName> episode = readEpisode(name, fromGroup, season, folderTitle);
    if (!episode)
        return readFilm(name, fromGroup, folders).value_or(VideoName());

    if (season) {
        if (!episode->seasonStated) {
            episode->season = season->number;
            episode->seasonStated = true;
        }
        if (episode->title.isEmpty())
            episode->title = season->series;
        folders.removeLast();
    }
    if (episode->title.isEmpty() && !folders.isEmpty())
        episode->title = cleaned(withSpaces(QString(folders.constLast()).remove(group)));
    return episode->title.isEmpty() ? VideoName() : *episode;
}

QString videoTitleKey(const QString &title)
{
    QString key = title.normalized(QString::NormalizationForm_KC).toCaseFolded();
    key.removeIf([](QChar character) { return !character.isLetterOrNumber() && !character.isSurrogate(); });
    return key.isEmpty() ? title : key;
}

} // namespace tempest
