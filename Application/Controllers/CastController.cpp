#include "Controllers/CastController.h"

#include "Controllers/ExtensionController.h"
#include "Settings/ISettingsStore.h"

#include <algorithm>

namespace tempest {
namespace {

const QString kLanguageKey = QStringLiteral("cast.language");

} // namespace

CastController::CastController(ICastFinder &finder, ISettingsStore &settings, ExtensionController &extensions, QObject *parent)
    : QObject(parent), m_finder(finder), m_settings(settings), m_extensions(extensions)
{
    connect(&extensions, &ExtensionController::itemChanged, this, &CastController::follow);
}

void CastController::follow()
{
    if (m_extensions.item().isNull()) { // Also before another title.
        if (m_state == NotAsked)
            return;
        m_finder.cancel();
        m_isWaiting = false;
        m_cast = {};
        setState(NotAsked);
    } else if (m_isWaiting) {
        ask();
    }
}

void CastController::load()
{
    if (m_extensions.item().isNull() || (m_state != NotAsked && m_state != Failed))
        return;
    setState(Loading);
    ask();
}

void CastController::ask()
{
    const QVariantMap item = m_extensions.item().toMap();
    m_isWaiting = item.value(QStringLiteral("loading")).toBool();
    if (m_isWaiting)
        return;
    const ICastFinder::Query query{.title = item.value(QStringLiteral("title")).toString(),
                                   .imdb = item.value(QStringLiteral("imdb")).toString(),
                                   .isFilm = item.value(QStringLiteral("isFilm")).toBool(),
                                   .season = std::max(1, m_extensions.season()),
                                   .episodes = int(m_extensions.shownEpisodes().size())};
    m_finder.find(query, [this](const std::optional<Cast> &cast) {
        m_cast = cast.value_or(Cast{});
        setState(!cast ? Failed : cast->roles.isEmpty() ? NothingFound : Found);
    });
}

void CastController::setState(State state)
{
    m_state = state;
    emit changed();
}

QString CastController::title() const
{
    return m_cast.year > 0 ? QStringLiteral("%1 (%2)").arg(m_cast.title).arg(m_cast.year) : m_cast.title;
}

QStringList CastController::languageNames() const
{
    QStringList names;
    QHash<QString, int> counts;
    for (const CastRole &role : m_cast.roles) {
        QStringList ofRole;
        for (const CastRole::Actor &actor : role.actors) {
            if (!actor.language.isEmpty() && !ofRole.contains(actor.language))
                ofRole.append(actor.language);
        }
        for (const QString &language : std::as_const(ofRole)) {
            if (++counts[language] == 1)
                names.append(language);
        }
    }
    std::ranges::stable_sort(names, std::ranges::greater(), [&](const QString &name) { return counts.value(name); });
    return names;
}

QVariantList CastController::languages() const
{
    QVariantList result;
    for (const QString &name : languageNames())
        result.append(QVariantMap{{QStringLiteral("value"), name}, {QStringLiteral("text"), name}});
    return result;
}

QString CastController::language() const
{
    const QStringList names = languageNames();
    const QString chosen = m_settings.value(kLanguageKey).toString(QStringLiteral("Japanese"));
    return names.contains(chosen) ? chosen : names.value(0);
}

void CastController::setLanguage(const QString &language)
{
    if (language == this->language())
        return;
    m_settings.setValue(kLanguageKey, language);
    emit changed();
}

QVariantList CastController::people() const
{
    const QString chosen = language();
    const bool hasLanguages = !chosen.isEmpty();
    QVariantList result;
    for (const CastRole &role : m_cast.roles) {
        QStringList actors;
        QString actorPicture;
        for (const CastRole::Actor &actor : role.actors) {
            if (actor.language != chosen)
                continue;
            if (actors.isEmpty())
                actorPicture = actor.picture;
            actors.append(actor.name);
        }
        const QString names = actors.join(QStringLiteral(", "));
        QVariantMap row;
        if (hasLanguages || role.actors.isEmpty()) {
            row = {{QStringLiteral("title"), role.character},
                   {QStringLiteral("details"), role.isMain ? tr("Main") : tr("Supporting")},
                   {QStringLiteral("picture"), role.picture},
                   {QStringLiteral("actor"), names},
                   {QStringLiteral("actorPicture"), actorPicture}};
        } else {
            row = {{QStringLiteral("title"), names},
                   {QStringLiteral("details"), role.character.isEmpty() ? QString() : (role.isVoice ? tr("voice of %1") : tr("as %1")).arg(role.character)},
                   {QStringLiteral("picture"), actorPicture.isEmpty() ? role.picture : actorPicture},
                   {QStringLiteral("actor"), QString()},
                   {QStringLiteral("actorPicture"), QString()}};
        }
        result.append(row);
    }
    return result;
}

} // namespace tempest
