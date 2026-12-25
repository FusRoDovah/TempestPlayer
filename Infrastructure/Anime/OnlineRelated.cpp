#include "OnlineRelated.h"

#include "AniListClient.h"
#include "Anime/EpisodeLabel.h"
#include "OnlineCast.h"

#include <QJsonArray>
#include <QJsonObject>

#include <algorithm>
#include <tuple>

namespace tempest {
namespace {

QString question()
{
    return QStringLiteral("query($id:Int){Media(id:$id){title{english romaji native}seasonYear siteUrl relations{edges{relationType(version:2)"
                          "node{id type format isAdult siteUrl title{english romaji native}startDate{year}coverImage{large}}}}}}");
}

QString titleOf(const QJsonValue &media)
{
    for (const auto *language : {u"english", u"romaji", u"native"}) {
        if (const QString title = media[u"title"][QStringView(language)].toString().simplified(); !title.isEmpty())
            return title;
    }
    return {};
}

/// What to watch next comes first, guests from elsewhere last.
qsizetype rankOf(const QString &relation)
{
    static const QStringList order{QStringLiteral("PREQUEL"), QStringLiteral("SEQUEL"), QStringLiteral("PARENT"), QStringLiteral("SIDE_STORY"),
                                   QStringLiteral("ALTERNATIVE"), QStringLiteral("SPIN_OFF"), QStringLiteral("SOURCE"), QStringLiteral("ADAPTATION")};
    const qsizetype at = order.indexOf(relation);
    return at >= 0 ? at : order.size() + (relation == u"CHARACTER" || relation == u"OTHER");
}

QList<RelatedTitle> titlesOf(const QJsonValue &media)
{
    QList<RelatedTitle> result;
    for (const QJsonValue &edge : media[u"relations"][u"edges"].toArray()) {
        const QJsonValue node = edge[u"node"];
        const QString picture = node[u"coverImage"][u"large"].toString();
        const RelatedTitle title{.id = node[u"id"].toInt(),
                                 .title = titleOf(node),
                                 .relation = edge[u"relationType"].toString(),
                                 .format = node[u"format"].toString(),
                                 .year = node[u"startDate"][u"year"].toInt(),
                                 .picture = picture.startsWith(u"https://") ? picture : QString(),
                                 .page = node[u"siteUrl"].toString(),
                                 .isAnime = node[u"type"].toString() == u"ANIME"};
        if (title.id > 0 && !title.title.isEmpty() && !node[u"isAdult"].toBool())
            result.append(title);
    }
    std::ranges::stable_sort(result, {}, [](const RelatedTitle &title) {
        const bool isMain = title.format == u"TV" || title.format == u"MANGA" || title.format == u"NOVEL";
        return std::tuple(rankOf(title.relation), !isMain, title.year > 0 ? title.year : 9999);
    });
    return result;
}

} // namespace

OnlineRelated::OnlineRelated(AniListClient &client, QString folder, QObject *parent)
    : QObject(parent), m_client(client), m_anime(client, std::move(folder))
{
}

void OnlineRelated::find(const Query &query, Done done)
{
    cancel();
    m_done = std::move(done);
    if (query.id > 0)
        return ask(query.id);
    const ICastFinder::Query wanted{withoutDubNote(query.title), query.imdb, query.isFilm, query.season, query.episodes};
    m_anime.find({.title = wanted.title}, [this, wanted](const std::optional<QList<AnimeEntry>> &entries) {
        if (!entries)
            return finish(std::nullopt);
        if (const std::optional<AnimeEntry> entry = OnlineCast::entryOf(wanted, *entries))
            return ask(entry->id);
        finish(Related{});
    });
}

void OnlineRelated::cancel()
{
    m_done = {};
    m_anime.cancel();
    if (m_question > 0)
        m_client.cancel(std::exchange(m_question, 0));
}

void OnlineRelated::ask(int id)
{
    if (const auto known = m_known.constFind(id); known != m_known.cend())
        return finish(*known);
    m_question = m_client.ask(question(), {{QStringLiteral("id"), id}}, [this, id](const AniListClient::Answer &answer) {
        m_question = 0;
        const QJsonValue media = answer.data[u"Media"];
        if (!media.isObject())
            return finish(std::nullopt);
        const Related related{titleOf(media), media[u"seasonYear"].toInt(), media[u"siteUrl"].toString(), titlesOf(media)};
        m_known.insert(id, related);
        finish(related);
    }, {}, true);
}

void OnlineRelated::finish(const std::optional<Related> &related)
{
    if (const Done done = std::exchange(m_done, {}))
        done(related);
}

} // namespace tempest
