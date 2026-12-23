#include "Controllers/StremioController.h"

#include <QSet>

namespace tempest {
namespace {

QString typeName(const QString &type)
{
    if (type == u"movie")
        return StremioController::tr("Films");
    if (type == u"series")
        return StremioController::tr("Series");
    if (type == u"channel")
        return StremioController::tr("Channels");
    if (type == u"tv")
        return StremioController::tr("TV");
    return type.isEmpty() ? type : type.at(0).toUpper() + type.sliced(1);
}

} // namespace

StremioController::StremioController(IExtensionHost &addons, QObject *parent)
    : QObject(parent), m_host(addons)
{
}

QVariantList StremioController::addons() const
{
    QVariantList result;
    for (const ExtensionInfo &addon : m_host.installed()) {
        const QJsonObject &manifest = addon.entry;
        QStringList types;
        for (const QJsonValue &type : manifest.value(u"types").toArray())
            types.append(typeName(type.toString()));
        QSet<QString> resources;
        for (const QJsonValue &resource : manifest.value(u"resources").toArray())
            resources.insert(resource.isObject() ? resource[u"name"].toString() : resource.toString());
        const qsizetype catalogs = manifest.value(u"catalogs").toArray().size();
        QStringList provides;
        if (catalogs > 0)
            provides.append(tr("Catalogs"));
        if (resources.contains(QStringLiteral("meta")))
            provides.append(tr("Details"));
        if (resources.contains(QStringLiteral("stream")))
            provides.append(tr("Streams"));
        if (resources.contains(QStringLiteral("subtitles")))
            provides.append(tr("Subtitles"));
        const bool configurable = manifest.value(u"behaviorHints")[u"configurable"].toBool();
        QUrl address = addon.code;
        address.setQuery(QString()); // May hold keys.
        result.append(QVariantMap{
            {QStringLiteral("id"), addon.id},
            {QStringLiteral("name"), addon.name},
            {QStringLiteral("description"), manifest.value(u"description").toString().simplified()},
            {QStringLiteral("version"), addon.version},
            {QStringLiteral("logo"), QUrl(addon.icon).scheme().startsWith(u"http") ? addon.icon : QString()},
            {QStringLiteral("address"), address.host()},
            {QStringLiteral("types"), types},
            {QStringLiteral("provides"), provides},
            {QStringLiteral("catalogs"), int(catalogs)},
            {QStringLiteral("adult"), addon.adult},
            {QStringLiteral("configureUrl"), configurable ? addon.website + QStringLiteral("/configure") : QString()},
        });
    }
    return result;
}

std::optional<QUrl> StremioController::manifestAddress(const QString &text)
{
    QString address = text.trimmed();
    if (address.startsWith(u"stremio://", Qt::CaseInsensitive))
        address = QStringLiteral("https://") + address.sliced(10);
    else if (!address.contains(u"://"))
        address = QStringLiteral("https://") + address;
    QUrl url(address);
    if (!url.isValid() || !(url.scheme() == u"https" || url.scheme() == u"http") || url.host().isEmpty())
        return std::nullopt;
    if (!url.path().endsWith(u"/manifest.json")) {
        QString path = url.path();
        while (path.endsWith(u'/'))
            path.chop(1);
        url.setPath(path + QStringLiteral("/manifest.json"));
    }
    return url;
}

bool StremioController::add(const QString &text)
{
    const std::optional<QUrl> address = manifestAddress(text);
    if (!address)
        return false;
    ++m_busy;
    m_error.clear();
    emit addonsChanged();
    m_host.fetchIndex(*address, [this](const ExtensionIndex &index, const QString &error) {
        if (!error.isEmpty() || index.extensions.isEmpty()) {
            --m_busy;
            m_error = error.isEmpty() ? tr("This address has no Stremio addon.") : error;
            emit addonsChanged();
            return;
        }
        const ExtensionInfo addon = index.extensions.constFirst();
        const bool known = std::ranges::any_of(m_host.installed(), [&](const ExtensionInfo &other) { return other.id == addon.id; });
        m_host.install(addon, [this, addon, known](const QString &error) {
            --m_busy;
            m_error = error;
            emit addonsChanged();
            if (error.isEmpty())
                emit notice(known ? tr("%1 is up to date.").arg(addon.name) : tr("%1 was added.").arg(addon.name));
        });
    });
    return true;
}

void StremioController::remove(const QString &id)
{
    m_host.remove(id);
    emit addonsChanged();
}

void StremioController::refresh()
{
    for (const ExtensionInfo &addon : m_host.installed()) {
        ++m_busy;
        m_host.fetchIndex(addon.code, [this, id = addon.id](const ExtensionIndex &index, const QString &) {
            const bool stillThere = std::ranges::any_of(m_host.installed(), [&](const ExtensionInfo &other) { return other.id == id; });
            if (stillThere && !index.extensions.isEmpty() && index.extensions.constFirst().id == id) {
                m_host.install(index.extensions.constFirst(), [this](const QString &) {
                    --m_busy;
                    emit addonsChanged();
                });
                return;
            }
            --m_busy; // Unreachable now: keep what is known.
            emit addonsChanged();
        });
    }
    emit addonsChanged();
}

} // namespace tempest
