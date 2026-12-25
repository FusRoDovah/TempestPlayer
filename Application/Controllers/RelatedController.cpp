#include "Controllers/RelatedController.h"

#include "Controllers/ExtensionController.h"

#include <algorithm>

namespace tempest {
namespace {

QString relationName(const QString &relation)
{
    if (relation == u"PREQUEL") return RelatedController::tr("Prequel");
    if (relation == u"SEQUEL") return RelatedController::tr("Sequel");
    if (relation == u"PARENT") return RelatedController::tr("Main story");
    if (relation == u"SIDE_STORY") return RelatedController::tr("Side story");
    if (relation == u"ALTERNATIVE") return RelatedController::tr("Alternative");
    if (relation == u"SPIN_OFF") return RelatedController::tr("Spin-off");
    if (relation == u"SOURCE") return RelatedController::tr("Original");
    if (relation == u"ADAPTATION") return RelatedController::tr("Adaptation");
    if (relation == u"SUMMARY") return RelatedController::tr("Summary");
    if (relation == u"COMPILATION") return RelatedController::tr("Compilation");
    if (relation == u"CONTAINS") return RelatedController::tr("Contains");
    if (relation == u"CHARACTER") return RelatedController::tr("Same characters");
    return RelatedController::tr("Related");
}

QString formatName(const QString &format)
{
    if (format == u"TV") return RelatedController::tr("TV series");
    if (format == u"TV_SHORT") return RelatedController::tr("Short series");
    if (format == u"ONA") return RelatedController::tr("Web series");
    if (format == u"OVA") return RelatedController::tr("OVA");
    if (format == u"SPECIAL") return RelatedController::tr("Special");
    if (format == u"MOVIE") return RelatedController::tr("Film");
    if (format == u"MUSIC") return RelatedController::tr("Music video");
    if (format == u"MANGA") return RelatedController::tr("Manga");
    if (format == u"NOVEL") return RelatedController::tr("Light novel");
    if (format == u"ONE_SHOT") return RelatedController::tr("One-shot manga");
    return {};
}

} // namespace

RelatedController::RelatedController(IRelatedFinder &finder, ExtensionController *extensions, QObject *parent)
    : QObject(parent), m_finder(finder), m_extensions(extensions)
{
    if (extensions)
        connect(extensions, &ExtensionController::itemChanged, this, &RelatedController::follow);
}

void RelatedController::follow()
{
    if (m_extensions->item().isNull()) { // Also before another title.
        if (m_state == NotAsked)
            return;
        m_finder.cancel();
        m_isWaiting = false;
        m_related = {};
        setState(NotAsked);
    } else if (m_isWaiting) {
        ask();
    }
}

void RelatedController::load()
{
    if (!m_extensions || m_extensions->item().isNull() || (m_state != NotAsked && m_state != Failed))
        return;
    setState(Loading);
    ask();
}

void RelatedController::loadFor(int id)
{
    if (id <= 0 || (id == m_id && m_state != Failed))
        return;
    m_id = id;
    m_related = {};
    setState(Loading);
    find({.id = id});
}

void RelatedController::ask()
{
    const QVariantMap item = m_extensions->item().toMap();
    m_isWaiting = item.value(QStringLiteral("loading")).toBool();
    if (m_isWaiting)
        return;
    if (!item.value(QStringLiteral("mayBeAnime"), true).toBool())
        return setState(NothingFound);
    find({.title = item.value(QStringLiteral("title")).toString(),
          .imdb = item.value(QStringLiteral("imdb")).toString(),
          .isFilm = item.value(QStringLiteral("isFilm")).toBool(),
          .season = std::max(1, m_extensions->season()),
          .episodes = int(m_extensions->shownEpisodes().size())});
}

void RelatedController::find(const IRelatedFinder::Query &query)
{
    m_finder.find(query, [this](const std::optional<Related> &related) {
        m_related = related.value_or(Related{});
        setState(!related ? Failed : related->titles.isEmpty() ? NothingFound : Found);
    });
}

void RelatedController::setState(State state)
{
    m_state = state;
    emit changed();
}

QString RelatedController::title() const
{
    return m_related.year > 0 ? QStringLiteral("%1 (%2)").arg(m_related.title).arg(m_related.year) : m_related.title;
}

QVariantList RelatedController::titles() const
{
    QVariantList result;
    for (const RelatedTitle &title : m_related.titles) {
        QStringList details{formatName(title.format), title.year > 0 ? QString::number(title.year) : QString()};
        details.removeAll(QString());
        result.append(QVariantMap{{QStringLiteral("id"), title.id},
                                  {QStringLiteral("title"), title.title},
                                  {QStringLiteral("relation"), relationName(title.relation)},
                                  {QStringLiteral("details"), details.join(QStringLiteral(" · "))},
                                  {QStringLiteral("picture"), title.picture},
                                  {QStringLiteral("page"), title.page},
                                  {QStringLiteral("isAnime"), title.isAnime}});
    }
    return result;
}

} // namespace tempest
