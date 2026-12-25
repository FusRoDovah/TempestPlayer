#include "OnlineCast.h"

#include "AniListClient.h"
#include "Anime/EpisodeLabel.h"
#include "Library/VideoName.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRegularExpression>

#include <chrono>

namespace tempest {
namespace {

using namespace std::chrono_literals;

constexpr qint64 kLargestAnswer = 16 * 1024 * 1024;
constexpr qsizetype kMostRoles = 60;
constexpr int kMainRoles = 6; ///< TVmaze lists them in order but does not say.

QString textOf(const QJsonValue &value)
{
    return value.toString().simplified();
}

/// Nothing for the grey face that AniList shows for people without a picture.
QString pictureOf(const QJsonValue &value)
{
    const QString address = value.toString();
    return address.startsWith(u"https://") && !address.endsWith(u"/default.jpg") ? address : QString();
}

/// "Name" for "Name (2019)".
QString withoutYear(const QString &title)
{
    static const QRegularExpression year(QStringLiteral("\\s*\\((?:19|20)\\d\\d\\)$"));
    return title.trimmed().remove(year);
}

bool isSameTitle(const QString &one, const QString &other)
{
    return videoTitleKey(withoutYear(one)) == videoTitleKey(withoutYear(other));
}

/// matchAnime() is for episodes and leaves films out.
std::optional<AnimeEntry> filmOf(const QString &title, const QList<AnimeEntry> &entries)
{
    for (const auto names : {&AnimeEntry::names, &AnimeEntry::synonyms}) {
        for (const AnimeEntry &entry : entries) {
            if (entry.format == AnimeEntry::Format::Film && std::ranges::any_of(entry.*names, [&](const QString &name) { return isSameTitle(name, title); }))
                return entry;
        }
    }
    return std::nullopt;
}

QString question()
{
    // AniList gives at most 25 characters at once.
    const QString people = QStringLiteral(
        "characters(page:%1,perPage:25,sort:[ROLE,RELEVANCE,ID]){edges{role node{name{full}image{large}}"
        "voiceActorRoles(sort:[RELEVANCE]){voiceActor{name{full}languageV2 image{large}}}}}");
    return QStringLiteral("query($id:Int){Media(id:$id){siteUrl one:%1 two:%2}}").arg(people.arg(1), people.arg(2));
}

QList<CastRole> aniListRoles(const QJsonValue &media)
{
    QList<CastRole> roles;
    for (const QJsonValue &page : {media[u"one"], media[u"two"]}) {
        for (const QJsonValue &edge : page[u"edges"].toArray()) {
            CastRole role{.character = textOf(edge[u"node"][u"name"][u"full"]),
                          .picture = pictureOf(edge[u"node"][u"image"][u"large"]),
                          .isMain = edge[u"role"].toString() == u"MAIN",
                          .isVoice = true};
            for (const QJsonValue &voice : edge[u"voiceActorRoles"].toArray()) {
                const QJsonValue actor = voice[u"voiceActor"];
                if (const QString name = textOf(actor[u"name"][u"full"]); !name.isEmpty())
                    role.actors.append({name, textOf(actor[u"languageV2"]), pictureOf(actor[u"image"][u"large"])});
            }
            if (!role.character.isEmpty())
                roles.append(role);
        }
    }
    return roles;
}

QList<CastRole> tvMazeRoles(const QJsonArray &cast)
{
    QList<CastRole> roles;
    for (const QJsonValue &entry : cast) {
        const CastRole::Actor actor{textOf(entry[u"person"][u"name"]), {}, pictureOf(entry[u"person"][u"image"][u"medium"])};
        const QString character = textOf(entry[u"character"][u"name"]);
        if (actor.name.isEmpty())
            continue;
        // One character, played by several people.
        const auto known = std::ranges::find(roles, character, &CastRole::character);
        if (!character.isEmpty() && known != roles.end())
            known->actors.append(actor);
        else if (roles.size() < kMostRoles)
            roles.append({character, pictureOf(entry[u"character"][u"image"][u"medium"]), roles.size() < kMainRoles, entry[u"voice"].toBool(), {actor}});
    }
    return roles;
}

} // namespace

OnlineCast::OnlineCast(AniListClient &client, Options options, QObject *parent)
    : QObject(parent), m_client(client), m_options(std::move(options)), m_anime(client, m_options.folder)
{
}

std::optional<AnimeEntry> OnlineCast::entryOf(const Query &query, const QList<AnimeEntry> &entries)
{
    if (query.isFilm) {
        const std::optional<AnimeEntry> film = filmOf(query.title, entries);
        // Without an IMDb ID, a film can also be a special or a series that just began.
        if (film || !query.imdb.isEmpty())
            return film;
    }
    // "Name Season 2" with "S2 E5" is not the second season of that.
    const int season = withoutSeason(query.title) == query.title ? query.season : 1;
    const std::optional<AnimeMatch> match = matchAnime(query.title, season, query.episodes, entries);
    return match ? std::optional(match->entry) : std::nullopt;
}

void OnlineCast::find(const Query &query, Done done)
{
    cancel();
    m_query = query;
    m_query.title = withoutDubNote(query.title);
    m_done = std::move(done);
    m_failed = false;
    if (const auto known = m_known.constFind(m_query.title + u'\n' + m_query.imdb + u'\n' + QString::number(m_query.season)); known != m_known.cend())
        return std::exchange(m_done, {})(*known);
    const Next last = [this] { giveUp(); };
    if (!m_query.imdb.isEmpty() && m_query.isFilm)
        askCinemetaFilm(m_query.imdb, last);
    else if (!m_query.imdb.isEmpty())
        askTvMaze(last);
    else // Extensions do not say whether a title is anime, but most are.
        askAniList([this, last] { m_query.isFilm ? askCinemeta(last) : askTvMaze(last); });
}

void OnlineCast::cancel()
{
    ++m_search;
    m_done = {};
    m_anime.cancel();
    if (m_question > 0)
        m_client.cancel(std::exchange(m_question, 0));
}

void OnlineCast::askAniList(Next next)
{
    m_anime.find({.title = m_query.title}, [this, next](const std::optional<QList<AnimeEntry>> &entries) {
        if (!entries) {
            m_failed = true;
            return next();
        }
        const std::optional<AnimeEntry> found = entryOf(m_query, *entries);
        if (!found)
            return next();
        m_question = m_client.ask(question(), {{QStringLiteral("id"), found->id}},
                                  [this, next, entry = *found](const AniListClient::Answer &answer) {
            m_question = 0;
            const QJsonValue media = answer.data[u"Media"];
            m_failed = m_failed || !media.isObject();
            const QList<CastRole> roles = aniListRoles(media);
            if (roles.isEmpty())
                return next();
            finish({entry.title, entry.year, QStringLiteral("AniList"), textOf(media[u"siteUrl"]), roles});
        }, {}, true);
    });
}

void OnlineCast::askTvMaze(Next next)
{
    if (m_query.imdb.isEmpty()) {
        const QString title = QString::fromLatin1(QUrl::toPercentEncoding(withoutSeason(withoutYear(m_query.title))));
        return load(m_options.tvmaze + QStringLiteral("/search/shows?q=") + title, [this, next](const QJsonDocument &json) {
            const QJsonArray results = json.array();
            // "Babylon 5" is a title of its own, "Dark Season 2" is not.
            for (const QString &wanted : {withoutYear(m_query.title), withoutSeason(withoutYear(m_query.title))}) {
                for (const QJsonValue &result : results) {
                    if (isSameTitle(result[u"show"][u"name"].toString(), wanted))
                        return askTvMazeCast(result[u"show"].toObject(), next);
                }
            }
            next();
        });
    }
    load(m_options.tvmaze + QStringLiteral("/lookup/shows?imdb=") + m_query.imdb, [this, next](const QJsonDocument &json) {
        const QJsonObject show = json.object();
        if (show.isEmpty())
            return askAniList(next); // Knows some that TVmaze does not.
        const Next people = [this, show, next] { askTvMazeCast(show, next); };
        // AniList knows more about anime.
        const QString language = show[u"language"].toString();
        const bool isAnime = show[u"type"].toString() == u"Animation" && (language == u"Japanese" || language == u"Chinese" || language == u"Korean");
        isAnime ? askAniList(people) : people();
    });
}

void OnlineCast::askTvMazeCast(const QJsonObject &show, Next next)
{
    load(m_options.tvmaze + QStringLiteral("/shows/%1/cast").arg(show[u"id"].toInt()), [this, show, next](const QJsonDocument &json) {
        const QList<CastRole> roles = tvMazeRoles(json.array());
        if (roles.isEmpty())
            return next();
        finish({textOf(show[u"name"]), show[u"premiered"].toString().first(qMin(4, show[u"premiered"].toString().size())).toInt(),
                QStringLiteral("TVmaze"), textOf(show[u"url"]), roles});
    });
}

void OnlineCast::askCinemeta(Next next)
{
    const QString title = QString::fromLatin1(QUrl::toPercentEncoding(withoutYear(m_query.title)));
    load(m_options.cinemeta + QStringLiteral("/catalog/movie/top/search=%1.json").arg(title), [this, next](const QJsonDocument &json) {
        for (const QJsonValue &film : json[u"metas"].toArray()) {
            if (isSameTitle(film[u"name"].toString(), m_query.title))
                return askCinemetaFilm(textOf(film[u"id"]), next);
        }
        next();
    });
}

void OnlineCast::askCinemetaFilm(const QString &imdb, Next next)
{
    load(m_options.cinemeta + QStringLiteral("/meta/movie/%1.json").arg(QString::fromLatin1(QUrl::toPercentEncoding(imdb))),
         [this, next](const QJsonDocument &json) {
        const QJsonValue film = json[u"meta"];
        const Next names = [this, film, next] {
            QList<CastRole> roles;
            for (const QJsonValue &name : film[u"cast"].toArray()) {
                if (const QString text = textOf(name); !text.isEmpty())
                    roles.append({.isMain = true, .actors = {{text}}});
            }
            if (roles.isEmpty())
                return next();
            finish({textOf(film[u"name"]), film[u"year"].toString().left(4).toInt(), QStringLiteral("Cinemeta"), {}, roles});
        };
        const bool isAnime = film[u"genres"].toArray().contains(QStringLiteral("Animation")) && isAnimeCountry(film[u"country"].toString());
        // Without an IMDb ID, AniList was asked already.
        isAnime && !m_query.imdb.isEmpty() ? askAniList(names) : names();
    });
}

void OnlineCast::load(const QString &address, Answer answer)
{
    QNetworkRequest request{QUrl(address)};
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("TempestPlayer/%1").arg(QCoreApplication::applicationVersion()));
    request.setTransferTimeout(20s);
    QNetworkReply *reply = m_client.network().get(request);
    connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 received) {
        if (received > kLargestAnswer)
            reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, search = m_search, answer = std::move(answer)] {
        reply->deleteLater();
        if (search != m_search)
            return;
        // Not knowing a title is an answer as well.
        const bool isUnknown = reply->error() == QNetworkReply::ContentNotFoundError;
        const QJsonDocument json = reply->error() == QNetworkReply::NoError ? QJsonDocument::fromJson(reply->readAll()) : QJsonDocument();
        if (json.isNull() && !isUnknown) {
            qInfo().noquote() << "Cast: no answer from" << reply->url().host() << reply->errorString();
            m_failed = true;
        }
        answer(json);
    });
}

void OnlineCast::finish(const Cast &cast)
{
    if (!m_failed) // Otherwise a better service may answer next time.
        m_known.insert(m_query.title + u'\n' + m_query.imdb + u'\n' + QString::number(m_query.season), cast);
    if (const Done done = std::exchange(m_done, {}))
        done(cast);
}

void OnlineCast::giveUp()
{
    if (const Done done = std::exchange(m_done, {}))
        done(m_failed ? std::nullopt : std::optional(Cast{}));
}

} // namespace tempest
