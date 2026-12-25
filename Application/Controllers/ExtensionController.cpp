#include "Controllers/ExtensionController.h"

#include "Anime/EpisodeLabel.h"
#include "Settings/ISettingsStore.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSet>
#include <QUrlQuery>
#include <QVersionNumber>

#include <algorithm>
#include <cstdlib>
#include <set>
#include <utility>

namespace tempest {
namespace {

const QString kRepositoriesKey = QStringLiteral("extensions.repositories");
const QString kNewestFirstKey = QStringLiteral("extensions.newestFirst");
const QString kSubtitleKey = QStringLiteral("extensions.subtitles"); ///< The label chosen last, or "off".
const QString kWatchingKey = QStringLiteral("extensions.watching");
const QString kFavoritesKey = QStringLiteral("extensions.favorites");
const QString kContinueWatchingOnKey = QStringLiteral("plugins.continueWatching");
const QString kFavoritesOnKey = QStringLiteral("plugins.favorites");
const QString kMangayomiOnKey = QStringLiteral("plugins.mangayomi");
const QString kStremioOnKey = QStringLiteral("plugins.stremio");
const QString kShowAdultKey = QStringLiteral("extensions.showAdult");
const QString kLanguagesKey = QStringLiteral("extensions.languages");

/// Codes that stand for every language rather than one.
bool isAnyLanguage(const QString &code)
{
    return code.isEmpty() || code == u"all" || code == u"multi";
}
constexpr qsizetype kMostWatching = 30;
constexpr qsizetype kMostFavorites = 500;

enum Role { TitleRole = Qt::UserRole, CoverRole };

/// Scripts also answer with numbers where text is expected.
QString textOf(const QJsonValue &value)
{
    return value.toVariant().toString().trimmed();
}

/// For showing pictures. Anything else, such as a file, is left out.
QString pictureFrom(const QJsonValue &value)
{
    const QUrl url(textOf(value));
    return url.scheme() == u"https" || url.scheme() == u"http" ? url.toString() : QString();
}

QString statusText(const QJsonValue &status)
{
    switch (status.toInt(-1)) {
    case 0: return ExtensionController::tr("Ongoing");
    case 1: return ExtensionController::tr("Completed");
    case 2: return ExtensionController::tr("On hold");
    case 3: return ExtensionController::tr("Canceled");
    case 4: return ExtensionController::tr("Finished");
    default: return {};
    }
}

QString dateText(const QJsonValue &milliseconds)
{
    const qint64 ms = textOf(milliseconds).toLongLong();
    return ms > 0 ? QLocale().toString(QDateTime::fromMSecsSinceEpoch(ms).date(), QLocale::ShortFormat) : QString();
}

/// Turns a setting as Mangayomi describes it into what the page needs.
std::optional<QVariantMap> readOption(const QJsonObject &entry, const QJsonObject &chosen)
{
    const QString key = entry.value(u"key").toString();
    static const struct {
        const char *name;
        const char *kind;
    } kinds[] = {{"listPreference", "choice"},
                 {"multiSelectListPreference", "choices"},
                 {"switchPreferenceCompat", "switch"},
                 {"checkBoxPreference", "switch"},
                 {"editTextPreference", "text"}};
    for (const auto &[name, kind] : kinds) {
        const QJsonObject details = entry.value(QLatin1String(name)).toObject();
        if (key.isEmpty() || details.isEmpty())
            continue;
        const QJsonArray names = details.value(u"entries").toArray();
        const QJsonArray values = details.value(u"entryValues").toArray();
        QVariantList choices;
        for (qsizetype i = 0; i < std::min(names.size(), values.size()); ++i)
            choices.append(QVariantMap{{QStringLiteral("text"), textOf(names[i])}, {QStringLiteral("value"), textOf(values[i])}});
        QJsonValue value = chosen.value(key);
        if (value.isUndefined()) {
            value = details.value(u"value");
            if (details.contains(u"valueIndex"))
                value = values.at(std::max(0, details.value(u"valueIndex").toInt()));
            else if (details.contains(u"values"))
                value = details.value(u"values");
        }
        return QVariantMap{{QStringLiteral("key"), key},
                           {QStringLiteral("kind"), QLatin1String(kind)},
                           {QStringLiteral("title"), textOf(details.value(u"title"))},
                           {QStringLiteral("summary"), textOf(details.value(u"summary"))},
                           {QStringLiteral("choices"), choices},
                           {QStringLiteral("value"), value.toVariant()}};
    }
    return std::nullopt;
}

} // namespace

QVariant CatalogModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};
    const CatalogItem &item = m_items.at(index.row());
    switch (role) {
    case TitleRole: return item.title;
    case CoverRole: return item.cover;
    }
    return {};
}

QHash<int, QByteArray> CatalogModel::roleNames() const
{
    return {{TitleRole, "title"}, {CoverRole, "cover"}};
}

void CatalogModel::clear()
{
    if (m_items.isEmpty())
        return;
    beginResetModel();
    m_items.clear();
    endResetModel();
}

void CatalogModel::append(const QList<CatalogItem> &items)
{
    if (items.isEmpty())
        return;
    beginInsertRows({}, int(m_items.size()), int(m_items.size() + items.size()) - 1);
    m_items += items;
    endInsertRows();
}

ExtensionController::ExtensionController(IExtensionHost &host, ISettingsStore &settings, IExtensionHost *addons, QObject *parent)
    : QObject(parent), m_host(host), m_addons(addons), m_settings(settings)
{
    for (const QJsonValue &address : settings.value(kRepositoriesKey).toArray())
        m_addresses.append(address.toString());
    for (const ExtensionInfo &extension : host.installed())
        m_installed.insert(extension.id, extension);
    m_watching = readSaved(settings.value(kWatchingKey));
    m_favorites = readSaved(settings.value(kFavoritesKey));
    m_continueWatchingOn = settings.value(kContinueWatchingOnKey, true).toBool();
    m_favoritesOn = settings.value(kFavoritesOnKey, true).toBool();
    m_mangayomiOn = settings.value(kMangayomiOnKey, true).toBool();
    m_stremioOn = settings.value(kStremioOnKey, true).toBool();
    m_showAdult = settings.value(kShowAdultKey, false).toBool();
    for (const QJsonValue &language : settings.value(kLanguagesKey).toArray())
        m_languages.append(language.toString());
    // Whether a saved title's plugin is installed.
    connect(this, &ExtensionController::catalogChanged, this, &ExtensionController::savedChanged);
}

// --- Managing ---

QVariantList ExtensionController::repositories() const
{
    QVariantList result;
    for (const QString &address : m_addresses) {
        const Repository repository = m_repositories.value(address);
        const QUrl url(address);
        const QList<ExtensionInfo> &offered = repository.index.extensions;
        result.append(QVariantMap{{QStringLiteral("address"), address},
                                  {QStringLiteral("name"), url.isLocalFile() ? QDir::toNativeSeparators(url.toLocalFile()) : address},
                                  {QStringLiteral("title"), repositoryTitle(url)},
                                  {QStringLiteral("isFile"), url.isLocalFile()},
                                  {QStringLiteral("error"), repository.error},
                                  {QStringLiteral("unsupported"), repository.index.unsupported},
                                  {QStringLiteral("count"), offered.size()},
                                  {QStringLiteral("installed"), std::ranges::count_if(offered, [this](const ExtensionInfo &extension) {
                                       return m_installed.contains(extension.id);
                                   })}});
    }
    return result;
}

QString ExtensionController::repositoryTitle(const QUrl &address)
{
    if (address.isLocalFile())
        return QFileInfo(address.toLocalFile()).fileName();
    // "Owner/project" for repositories on GitHub, which most are.
    const QStringList parts = address.path().split(u'/', Qt::SkipEmptyParts);
    if ((address.host() == u"raw.githubusercontent.com" || address.host() == u"github.com"
         || address.host() == u"cdn.jsdelivr.net") && parts.size() >= 2) {
        const qsizetype at = parts.first() == u"gh" && parts.size() >= 3 ? 1 : 0;
        return parts.at(at) + u'/' + parts.at(at + 1).section(u'@', 0, 0);
    }
    return address.host() + (parts.size() > 1 ? u'/' + parts.first() : QString());
}

const ExtensionInfo *ExtensionController::listed(const QString &id) const
{
    const ExtensionInfo *best = nullptr;
    for (const Repository &repository : m_repositories) {
        for (const ExtensionInfo &extension : repository.index.extensions) {
            if (extension.id == id && (!best || isNewer(extension.version, best->version)))
                best = &extension;
        }
    }
    return best;
}

QVariantMap ExtensionController::extensionRow(const ExtensionInfo &extension) const
{
    const bool installed = m_installed.contains(extension.id);
    const ExtensionInfo *offered = installed ? listed(extension.id) : nullptr;
    return {
        {QStringLiteral("id"), extension.id},
        {QStringLiteral("name"), extension.name},
        {QStringLiteral("language"), extension.language},
        {QStringLiteral("version"), extension.version},
        {QStringLiteral("website"), QUrl(extension.website).host()},
        {QStringLiteral("icon"), pictureFrom(extension.icon)},
        {QStringLiteral("adult"), extension.adult},
        {QStringLiteral("installed"), installed},
        {QStringLiteral("update"), offered && isNewer(offered->version, extension.version) ? offered->version : QString()},
        {QStringLiteral("own"), extension.own},
        {QStringLiteral("busy"), m_installing.contains(extension.id)},
    };
}

bool ExtensionController::passesFilters(const ExtensionInfo &extension) const
{
    if (extension.adult && !m_showAdult)
        return false;
    const QString language = extension.language.trimmed().toLower();
    return m_languages.isEmpty() || isAnyLanguage(language) || m_languages.contains(language);
}

QVariantList ExtensionController::extensions() const
{
    // Installed ones as installed, so that an update shows.
    QList<ExtensionInfo> shown;
    QSet<QString> seen;
    const auto add = [&](const ExtensionInfo &extension) {
        if (seen.contains(extension.id))
            return;
        seen.insert(extension.id);
        shown.append(m_installed.contains(extension.id) ? m_installed.value(extension.id) : *listed(extension.id));
    };
    if (const auto repository = m_repositories.constFind(m_repositoryFilter); repository != m_repositories.cend()) {
        for (const ExtensionInfo &extension : repository->index.extensions)
            add(extension);
    } else {
        for (const ExtensionInfo &extension : std::as_const(m_installed)) {
            if (m_repositoryFilter != u"own" || extension.own)
                add(extension);
        }
        if (m_repositoryFilter.isEmpty()) {
            for (const Repository &each : m_repositories) {
                for (const ExtensionInfo &extension : each.index.extensions)
                    add(extension);
            }
        }
        std::ranges::stable_sort(shown, [](const ExtensionInfo &a, const ExtensionInfo &b) { return a.name.localeAwareCompare(b.name) < 0; });
    }
    const QStringList words = m_searchText.split(u' ', Qt::SkipEmptyParts);
    QVariantList result;
    for (const ExtensionInfo &extension : std::as_const(shown)) {
        const QString text = extension.name + u'\n' + extension.language + u'\n' + languageName(extension.language) + u'\n' + extension.website;
        if (passesFilters(extension) && std::ranges::all_of(words, [&](const QString &word) { return text.contains(word, Qt::CaseInsensitive); }))
            result.append(extensionRow(extension));
    }
    return result;
}

QVariantList ExtensionController::installed() const
{
    QList<ExtensionInfo> sorted = m_installed.values();
    std::ranges::stable_sort(sorted, [](const ExtensionInfo &a, const ExtensionInfo &b) { return a.name.localeAwareCompare(b.name) < 0; });
    QVariantList result;
    for (const ExtensionInfo &extension : std::as_const(sorted))
        result.append(extensionRow(extension));
    return result;
}

int ExtensionController::hiddenCount() const
{
    QSet<QString> hidden;
    for (auto repository = m_repositories.cbegin(); repository != m_repositories.cend(); ++repository) {
        if (!m_repositoryFilter.isEmpty() && repository.key() != m_repositoryFilter)
            continue;
        for (const ExtensionInfo &extension : repository->index.extensions) {
            if (!passesFilters(extension))
                hidden.insert(extension.id);
        }
    }
    return int(hidden.size());
}

void ExtensionController::setShowAdult(bool show)
{
    if (show == m_showAdult)
        return;
    m_showAdult = show;
    m_settings.setValue(kShowAdultKey, show);
    m_settings.save();
    if (!show && m_source.adult)
        openSource({});
    emit catalogChanged();
}

void ExtensionController::setLanguages(const QStringList &languages)
{
    QStringList chosen;
    for (const QString &language : languages) {
        const QString code = language.trimmed().toLower();
        if (!isAnyLanguage(code) && !chosen.contains(code))
            chosen.append(code);
    }
    chosen.sort();
    if (chosen == m_languages)
        return;
    m_languages = chosen;
    m_settings.setValue(kLanguagesKey, QJsonArray::fromStringList(chosen));
    m_settings.save();
    emit catalogChanged();
}

QVariantList ExtensionController::availableLanguages() const
{
    QSet<QString> codes(m_languages.cbegin(), m_languages.cend());
    for (const Repository &repository : m_repositories) {
        for (const ExtensionInfo &extension : repository.index.extensions) {
            if (const QString code = extension.language.trimmed().toLower(); !isAnyLanguage(code))
                codes.insert(code);
        }
    }
    QVariantList result;
    for (const QString &code : codes)
        result.append(QVariantMap{{QStringLiteral("value"), code}, {QStringLiteral("text"), languageName(code)}});
    std::ranges::sort(result, [](const QVariant &a, const QVariant &b) {
        return a.toMap().value(QStringLiteral("text")).toString().localeAwareCompare(b.toMap().value(QStringLiteral("text")).toString()) < 0;
    });
    return result;
}

QString ExtensionController::languageName(const QString &code)
{
    const QString trimmed = code.trimmed();
    if (isAnyLanguage(trimmed.toLower()))
        return tr("All languages");
    const QLocale locale(trimmed);
    if (locale.language() == QLocale::C || locale.language() == QLocale::AnyLanguage)
        return trimmed.toUpper();
    return QLocale::languageToString(locale.language());
}

void ExtensionController::setRepositoryFilter(const QString &address)
{
    const QString filter = address == u"own" || m_addresses.contains(address) ? address : QString();
    if (filter == m_repositoryFilter)
        return;
    m_repositoryFilter = filter;
    emit catalogChanged();
}

void ExtensionController::setSearchText(const QString &text)
{
    if (text == m_searchText)
        return;
    m_searchText = text;
    emit catalogChanged();
}

std::optional<QUrl> ExtensionController::repositoryFrom(const QString &text)
{
    // Windows puts quotes around a copied path.
    static const QRegularExpression path(QStringLiteral(R"x(^"?([a-z]:[\\/][^"]+)"?$)x"), QRegularExpression::CaseInsensitiveOption);
    if (const auto match = path.match(text.trimmed()); match.hasMatch())
        return QUrl::fromLocalFile(QDir::fromNativeSeparators(match.captured(1)));
    QUrl url(text.trimmed());
    if (url.isLocalFile())
        return url.fileName().isEmpty() ? std::nullopt : std::optional(url);
    if (url.scheme() == u"mangayomi") {
        // mangayomi://add-repo?repo_name=...&anime_url=https://...
        url = QUrl(QUrlQuery(url).queryItemValue(QStringLiteral("anime_url"), QUrl::FullyDecoded));
    } else if (!text.contains(u"://")) {
        url = QUrl(u"https://" + text.trimmed());
    }
    const bool isWeb = url.scheme() == u"https" || url.scheme() == u"http";
    return url.isValid() && isWeb && !url.host().isEmpty() && url.path().size() > 1 ? std::optional(url) : std::nullopt;
}

bool ExtensionController::isNewer(const QString &version, const QString &than)
{
    return QVersionNumber::compare(QVersionNumber::fromString(version).normalized(), QVersionNumber::fromString(than).normalized()) > 0;
}

bool ExtensionController::addRepository(const QString &text)
{
    const std::optional<QUrl> url = repositoryFrom(text);
    if (!url)
        return false;
    const QString address = url->toString();
    if (!m_addresses.contains(address)) {
        m_addresses.append(address);
        m_settings.setValue(kRepositoriesKey, QJsonArray::fromStringList(m_addresses));
    }
    fetch(address);
    return true;
}

void ExtensionController::removeRepository(const QString &address)
{
    if (!m_addresses.removeOne(address))
        return;
    m_repositories.remove(address);
    if (m_repositoryFilter == address)
        m_repositoryFilter.clear();
    m_settings.setValue(kRepositoriesKey, QJsonArray::fromStringList(m_addresses));
    emit catalogChanged();
}

void ExtensionController::refresh()
{
    for (const QString &address : std::as_const(m_addresses))
        fetch(address);
}

void ExtensionController::ensureCatalog()
{
    if (m_repositories.isEmpty() && !isRefreshing())
        refresh();
}

void ExtensionController::fetch(const QString &address)
{
    ++m_fetching;
    emit catalogChanged();
    m_host.fetchIndex(QUrl(address), [this, address](const ExtensionIndex &index, const QString &error) {
        --m_fetching;
        if (m_addresses.contains(address)) {
            Repository &repository = m_repositories[address];
            repository.error = error;
            if (error.isEmpty())
                repository.index = index; // Otherwise keep what is known.
        }
        emit catalogChanged();
    });
}

void ExtensionController::install(const QString &id)
{
    const ExtensionInfo *offered = listed(id);
    if (!offered || m_installing.contains(id))
        return;
    m_installing.append(id);
    emit catalogChanged();
    m_host.install(*offered, [this, extension = *offered](const QString &error) {
        m_installing.removeOne(extension.id);
        if (error.isEmpty()) {
            m_installed.insert(extension.id, extension);
            if (extension.id == m_source.id)
                openSource(extension.id); // Starts anew with the new version.
        } else {
            emit notice(error);
        }
        emit catalogChanged();
    });
}

void ExtensionController::remove(const QString &id)
{
    m_host.remove(id);
    m_installed.remove(id);
    if (id == m_optionsId) {
        m_optionsId.clear();
        m_options.clear();
        emit optionsChanged();
    }
    if (id == m_source.id)
        openSource({});
    emit catalogChanged();
}

// --- Writing ---

QVariantMap ExtensionController::draft(const QString &id) const
{
    const ExtensionInfo extension = m_installed.value(id);
    const bool isNew = extension.id.isEmpty();
    return {{QStringLiteral("id"), extension.id},
            {QStringLiteral("name"), extension.name},
            {QStringLiteral("language"), isNew ? QStringLiteral("en") : extension.language},
            {QStringLiteral("website"), extension.website},
            {QStringLiteral("script"), isNew ? examples().constFirst().toMap().value(QStringLiteral("script")) : m_host.script(id)}};
}

QVariantList ExtensionController::examples()
{
    const auto read = [](const QString &name) {
        QFile file(QStringLiteral(":/tempest/examples/") + name);
        // A checkout on Windows may give the files CRLF; the editor only keeps LF.
        return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()).replace(QStringLiteral("\r\n"), QStringLiteral("\n"))
                                              : QString();
    };
    return {QVariantMap{{QStringLiteral("name"), tr("Short example")},
                        {QStringLiteral("description"), tr("One film and the least an extension needs.")},
                        {QStringLiteral("website"), QString()},
                        {QStringLiteral("script"), read(QStringLiteral("Short.js"))}},
            QVariantMap{{QStringLiteral("name"), tr("Full template")},
                        {QStringLiteral("description"), tr("Every function, with series, subtitles and settings, explained in comments.")},
                        {QStringLiteral("website"), QStringLiteral("https://archive.org")},
                        {QStringLiteral("script"), read(QStringLiteral("Full.js"))}}};
}

QString ExtensionController::saveDraft(const QVariantMap &draft)
{
    const auto text = [&](const char *key) { return draft.value(QLatin1String(key)).toString().trimmed(); };
    const QString name = text("name");
    if (name.isEmpty()) {
        setDraftState(DraftFails, tr("Enter a name first."));
        return {};
    }
    QString id = text("id");
    if (const auto known = m_installed.constFind(id); known != m_installed.cend() && !known->own)
        return {};
    // Repositories use small numbers.
    while (id.isEmpty() || (id != text("id") && m_installed.contains(id)))
        id = QString::number((qint64(1) << 40) + QRandomGenerator::global()->generate());
    const QString website = text("website");
    const ExtensionInfo extension{
        .id = id,
        .name = name,
        .language = text("language"),
        .version = QStringLiteral("1.0"),
        .website = website,
        .icon = {},
        .code = {},
        .own = true,
        // As repositories have it, because scripts can read it.
        .entry = {{QStringLiteral("id"), id.toLongLong()},
                  {QStringLiteral("name"), name},
                  {QStringLiteral("lang"), text("language")},
                  {QStringLiteral("baseUrl"), website},
                  {QStringLiteral("version"), QStringLiteral("1.0")},
                  {QStringLiteral("itemType"), 1},
                  {QStringLiteral("sourceCodeLanguage"), 1},
                  {QStringLiteral("tempestOwn"), true}},
    };
    if (const QString error = m_host.saveOwn(extension, draft.value(QStringLiteral("script")).toString()); !error.isEmpty()) {
        setDraftState(DraftFails, error);
        return {};
    }
    m_installed.insert(id, extension);
    if (id == m_source.id)
        openSource(id);
    emit catalogChanged();

    setDraftState(DraftTesting);
    m_host.call(id, QStringLiteral("getPopular"), {1}, [this, request = m_draftRequest](const QJsonValue &result, const QString &error) {
        if (request != m_draftRequest)
            return;
        const qsizetype count = result[u"list"].toArray().size();
        if (!error.isEmpty())
            setDraftState(DraftFails, tr("Saved, but it reports: %1").arg(error));
        else if (count == 0)
            setDraftState(DraftFails, tr("Saved, but getPopular() returned no titles."));
        else
            setDraftState(DraftWorks, count == 1 ? tr("Saved. It lists 1 title.") : tr("Saved. It lists %1 titles.").arg(count));
    });
    return id;
}

void ExtensionController::closeDraft()
{
    setDraftState(DraftOpen);
}

void ExtensionController::setDraftState(DraftState state, const QString &result)
{
    ++m_draftRequest; // Earlier tests do not matter any more.
    m_draftState = state;
    m_draftResult = result;
    emit draftChanged();
}

// --- Looking around ---

QVariantList ExtensionController::sources() const
{
    QVariantList result;
    for (const ExtensionInfo &extension : m_mangayomiOn ? m_host.installed() : QList<ExtensionInfo>()) {
        if (extension.adult && !m_showAdult)
            continue;
        const QString text = extension.language.isEmpty() ? extension.name
                                                          : QStringLiteral("%1 (%2)").arg(extension.name, extension.language);
        result.append(QVariantMap{{QStringLiteral("value"), extension.id}, {QStringLiteral("text"), text}});
    }
    // Only addons with catalogs have something to look into.
    for (const ExtensionInfo &addon : m_stremioOn && m_addons ? m_addons->installed() : QList<ExtensionInfo>()) {
        if ((addon.adult && !m_showAdult) || addon.entry.value(u"catalogs").toArray().isEmpty())
            continue;
        result.append(QVariantMap{{QStringLiteral("value"), addon.id}, {QStringLiteral("text"), tr("%1 (Stremio)").arg(addon.name)}});
    }
    return result;
}

void ExtensionController::openSource(const QString &id)
{
    const int request = ++m_sourceRequest;
    // Not while the plugin is off, nor one that the adult filter hides.
    const ExtensionInfo chosen = sourceFor(id).value_or(ExtensionInfo());
    const bool pluginOn = isStremioAddon(chosen.id) ? m_stremioOn : m_mangayomiOn;
    m_source = pluginOn && (!chosen.adult || m_showAdult) ? chosen : ExtensionInfo();
    m_hasLatest = false;
    m_options.clear();
    m_optionsId.clear();
    ++m_optionsRequest;
    emit sourceChanged();
    emit optionsChanged();
    if (m_source.id.isEmpty()) {
        ++m_resultsRequest;
        m_loading = false;
        m_resultsError.clear();
        m_results.clear();
        clearItem();
        emit resultsChanged();
        return;
    }
    show(Popular);
    hostOf(m_source.id).call(m_source.id, QStringLiteral("supportsLatest"), {}, [this, request](const QJsonValue &result, const QString &error) {
        if (request != m_sourceRequest)
            return;
        m_hasLatest = error.isEmpty() && result.toBool();
        emit sourceChanged();
    });
}

void ExtensionController::show(Listing listing, const QString &query)
{
    if (m_source.id.isEmpty())
        return;
    m_query = query.trimmed();
    m_listing = listing == Search && m_query.isEmpty() ? Popular : listing;
    m_page = 0;
    m_hasMore = true;
    m_loading = false;
    m_results.clear();
    clearItem();
    loadPage();
}

void ExtensionController::loadMore()
{
    if (!m_loading && m_hasMore && m_resultsError.isEmpty())
        loadPage();
}

void ExtensionController::loadPage()
{
    const int request = ++m_resultsRequest;
    const int page = m_page + 1;
    m_loading = true;
    m_resultsError.clear();
    emit resultsChanged();

    const auto done = [this, request, page](const QJsonValue &result, const QString &error) {
        if (request != m_resultsRequest)
            return;
        m_loading = false;
        m_resultsError = error;
        QList<CatalogItem> items;
        for (const QJsonValue &entry : result[u"list"].toArray()) {
            const CatalogItem item{textOf(entry[u"name"]), textOf(entry[u"link"]), pictureFrom(entry[u"imageUrl"])};
            // Some sites repeat their last page for ever.
            const auto isSame = [&](const CatalogItem &other) { return other.link == item.link; };
            if (!item.link.isEmpty() && !std::ranges::any_of(m_results.items(), isSame) && !std::ranges::any_of(items, isSame))
                items.append(item);
        }
        m_page = page;
        m_hasMore = result[u"hasNextPage"].toBool() && !items.isEmpty();
        m_results.append(items);
        emit resultsChanged();
    };
    if (m_listing == Search)
        hostOf(m_source.id).call(m_source.id, QStringLiteral("search"), {m_query, page, QJsonArray()}, done);
    else
        hostOf(m_source.id).call(m_source.id, m_listing == Latest ? QStringLiteral("getLatestUpdates") : QStringLiteral("getPopular"), {page}, done);
}

void ExtensionController::clearItem()
{
    ++m_itemRequest;
    m_item.reset();
    m_itemLink.clear();
    m_episodes.clear();
    m_season = 0;
    emit itemChanged();
    emit shownChanged();
    emit savedChanged();
    clearStreams();
}

void ExtensionController::closeItem()
{
    if (m_item)
        clearItem();
}

void ExtensionController::openItem(int row)
{
    if (row >= 0 && row < m_results.items().size())
        openLink(m_results.items().at(row));
}

void ExtensionController::openLink(const CatalogItem &chosen)
{
    clearItem();
    m_itemLink = chosen.link;
    m_item = QVariantMap{{QStringLiteral("title"), chosen.title},
                         {QStringLiteral("cover"), chosen.cover},
                         {QStringLiteral("loading"), true}};
    emit itemChanged();
    emit savedChanged();
    const int request = m_itemRequest;
    hostOf(m_source.id).call(m_source.id, QStringLiteral("getDetail"), {chosen.link},
                [this, request, chosen, resume = std::exchange(m_resume, std::nullopt)](const QJsonValue &result, const QString &error) {
        if (request != m_itemRequest)
            return;
        const auto either = [](const QString &first, const QString &second) { return first.isEmpty() ? second : first; };
        QStringList genres;
        for (const QJsonValue &genre : result[u"genre"].toArray())
            genres.append(textOf(genre));
        genres.removeAll(QString());
        m_item = QVariantMap{
            {QStringLiteral("title"), either(textOf(result[u"name"]), chosen.title)},
            {QStringLiteral("cover"), either(pictureFrom(result[u"imageUrl"]), chosen.cover)},
            {QStringLiteral("description"), textOf(result[u"description"])},
            {QStringLiteral("genres"), genres},
            {QStringLiteral("status"), statusText(result[u"status"])},
            {QStringLiteral("author"), textOf(result[u"author"])},
            {QStringLiteral("imdb"), textOf(result[u"imdb"])},
            {QStringLiteral("mayBeAnime"), result[u"mayBeAnime"].toBool(true)},
            {QStringLiteral("loading"), false},
            {QStringLiteral("error"), error},
        };
        const QJsonArray chapters = result[u"chapters"].toArray();
        for (const QJsonValue &entry : chapters.isEmpty() ? result[u"episodes"].toArray() : chapters) {
            const QString link = textOf(entry[u"url"]);
            if (link.isEmpty())
                continue;
            QStringList details{dateText(entry[u"dateUpload"]), textOf(entry[u"duration"]), textOf(entry[u"scanlator"])};
            details.removeAll(QString());
            const QString title = either(textOf(entry[u"name"]), tr("Episode %1").arg(m_episodes.size() + 1));
            m_episodes.append({title, details.join(QStringLiteral(" · ")), link, textOf(entry[u"dateUpload"]).toLongLong(), readEpisodeLabel(title).season});
        }
        if (isListedNewestFirst(m_episodes))
            std::ranges::reverse(m_episodes);
        // Extensions do not tell films apart, addons do.
        m_item->insert(QStringLiteral("isFilm"), result[u"isFilm"].toBool(m_episodes.size() == 1 && m_episodes.constFirst().season == 0));
        m_season = seasonToShow();
        emit shownChanged();
        emit itemChanged();
        if (const int at = resume ? resumeAt(*resume) : -1; at >= 0)
            openEpisode(at);
        else if (m_episodes.size() == 1)
            openEpisode(0); // A film.
        else if (resume && resume->watched && error.isEmpty())
            emit notice(tr("There is no episode after %1 yet.").arg(resume->episode));
    });
}

bool ExtensionController::isListedNewestFirst(const QList<Episode> &episodes)
{
    // Most steps decide: lists also have specials, dubs and seasons in between.
    int byNumber = 0;
    int byDate = 0;
    for (qsizetype i = 1; i < episodes.size(); ++i) {
        const EpisodeLabel one = readEpisodeLabel(episodes.at(i - 1).title);
        const EpisodeLabel two = readEpisodeLabel(episodes.at(i).title);
        if (one.number > 0 && two.number > 0 && (one.season > 0) == (two.season > 0)) {
            const auto step = std::pair(two.season, two.number) <=> std::pair(one.season, one.number);
            byNumber += step > 0 ? 1 : step < 0 ? -1 : 0;
        }
        if (const qint64 first = episodes.at(i - 1).date, second = episodes.at(i).date; first > 0 && second > 0)
            byDate += second > first ? 1 : second < first ? -1 : 0;
    }
    return byNumber != 0 ? byNumber < 0 : byDate < 0;
}

bool ExtensionController::isNewestFirst() const
{
    return m_settings.value(kNewestFirstKey, false).toBool();
}

void ExtensionController::setNewestFirst(bool on)
{
    if (on == isNewestFirst())
        return;
    m_settings.setValue(kNewestFirstKey, on);
    emit shownChanged();
}

QVariantList ExtensionController::seasons() const
{
    std::set<int> numbers;
    bool hasOther = false; // Than specials.
    for (const Episode &episode : m_episodes) {
        numbers.insert(episode.season);
        hasOther |= episode.season == 0 && readEpisodeLabel(episode.title).number > 0;
    }
    if (numbers.size() < 2)
        return {};
    const auto option = [](const QString &text, int value) {
        return QVariantMap{{QStringLiteral("text"), text}, {QStringLiteral("value"), value}};
    };
    QVariantList result;
    for (const int number : numbers) {
        if (number > 0)
            result.append(option(tr("Season %1").arg(number), number));
    }
    if (numbers.contains(0))
        result.append(option(hasOther ? tr("Other") : tr("Specials"), 0));
    return result;
}

void ExtensionController::setSeason(int season)
{
    if (season == m_season || std::ranges::find(m_episodes, season, &Episode::season) == m_episodes.cend())
        return;
    m_season = season;
    emit shownChanged();
}

int ExtensionController::seasonToShow() const
{
    const auto watching = std::ranges::find_if(m_watching, [this](const Saved &entry) { return entry.source == m_source.id && entry.link == m_itemLink; });
    if (watching != m_watching.cend()) {
        if (const auto at = std::ranges::find(m_episodes, watching->episodeLink, &Episode::link); at != m_episodes.cend())
            return at->season;
    }
    int first = 0;
    for (const Episode &episode : m_episodes) {
        if (episode.season > 0 && (first == 0 || episode.season < first))
            first = episode.season;
    }
    return first;
}

QVariantList ExtensionController::shownEpisodes() const
{
    QVariantList result;
    for (qsizetype row = 0; row < m_episodes.size(); ++row) {
        if (const Episode &episode = m_episodes.at(row); episode.season == m_season)
            result.append(QVariantMap{{QStringLiteral("title"), episode.title}, {QStringLiteral("details"), episode.details}, {QStringLiteral("row"), row}});
    }
    if (isNewestFirst())
        std::ranges::reverse(result);
    return result;
}

QVariantList ExtensionController::episodes() const
{
    QVariantList result;
    for (const Episode &episode : m_episodes)
        result.append(QVariantMap{{QStringLiteral("title"), episode.title}, {QStringLiteral("details"), episode.details}});
    return result;
}

void ExtensionController::clearStreams()
{
    ++m_streamsRequest;
    m_episode = -1;
    m_streams.clear();
    m_streamsLoading = false;
    m_streamsError.clear();
    emit streamsChanged();
}

void ExtensionController::openEpisode(int row)
{
    if (row < 0 || row >= m_episodes.size())
        return;
    clearStreams();
    m_episode = row;
    m_streamsLoading = true;
    emit streamsChanged();
    const int request = m_streamsRequest;
    const Episode chosen = m_episodes.at(row);
    setSeason(chosen.season);
    const QString title = streamTitle(m_item->value(QStringLiteral("title")).toString(), m_episodes, row);
    hostOf(m_source.id).call(m_source.id, QStringLiteral("getVideoList"), {chosen.link}, [this, request, title](const QJsonValue &result, const QString &error) {
        if (request != m_streamsRequest)
            return;
        m_streamsLoading = false;
        m_streamsError = error;
        bool hasOther = false;
        m_streams = readStreams(result, title, hasOther);
        if (m_streamsError.isEmpty() && m_streams.isEmpty())
            m_streamsError = noStreamsText(hasOther);
        emit streamsChanged();
    });
}

QString ExtensionController::streamTitle(const QString &series, const QList<Episode> &episodes, int episode)
{
    if (episodes.size() == 1)
        return series;
    const QString &title = episodes.at(episode).title;
    return title.contains(series, Qt::CaseInsensitive) ? title : QStringLiteral("%1 - %2").arg(series, title);
}

QString ExtensionController::noStreamsText(bool hasOther)
{
    return hasOther ? tr("This is only offered as a torrent, which TempestPlayer cannot play.") : tr("The extension found no streams.");
}

QList<ExtensionController::Stream> ExtensionController::readStreams(const QJsonValue &list, const QString &title, bool &hasOther) const
{
    const auto readTracks = [this](const QJsonValue &entries) {
        QList<StreamRequest::Track> tracks;
        for (const QJsonValue &entry : entries.toArray()) {
            const QString file = textOf(entry[u"file"]);
            if (const QUrl source = webAddress(file); source.isValid())
                tracks.append({.source = source, .label = textOf(entry[u"label"])});
            else if (isSubtitleText(file))
                tracks.append({.source = {}, .label = textOf(entry[u"label"]), .text = withCueBreaks(file)});
        }
        return tracks;
    };
    QList<Stream> streams;
    for (const QJsonValue &entry : list.toArray()) {
        const QUrl source = webAddress(textOf(entry[u"url"]));
        if (!source.isValid()) {
            hasOther = true; // Such as a torrent.
            continue;
        }
        Stream stream{{.source = source,
                       .title = title,
                       .headers = {},
                       .subtitles = readTracks(entry[u"subtitles"]),
                       .audio = readTracks(entry[u"audios"])},
                      textOf(entry[u"quality"])};
        const QJsonObject headers = entry[u"headers"].toObject();
        for (auto header = headers.begin(); header != headers.end(); ++header)
            stream.request.headers.insert(header.key(), textOf(header.value()));
        const auto isSame = [&](const Stream &other) { return other.request == stream.request && other.label == stream.label; };
        if (!std::ranges::any_of(streams, isSame))
            streams.append(stream);
    }
    return streams;
}

QString ExtensionController::withCueBreaks(QString text)
{
    // Some sites leave out the empty lines between the entries of SRT
    // subtitles, so the number of the next entry would show as text.
    static const QRegularExpression missing(QStringLiteral(R"((?<=[^\n]\n)(\d+\n\d+:\d\d:\d\d[,.]\d+ +--> ))"));
    return text.replace(QStringLiteral("\r\n"), QStringLiteral("\n")).replace(missing, QStringLiteral("\n\\1"));
}

bool ExtensionController::isSubtitleText(const QString &text)
{
    // Some extensions decode the subtitles themselves. Timings tell them from paths.
    constexpr qsizetype kLargest = 16 * 1024 * 1024;
    return text.size() <= kLargest && text.contains(QStringLiteral("-->"));
}

QUrl ExtensionController::webAddress(const QString &text) const
{
    const QUrl url(text);
    return (url.scheme() == u"https" || url.scheme() == u"http") && !url.host().isEmpty() ? url : QUrl();
}

QVariantList ExtensionController::streams() const
{
    QVariantList result;
    for (const Stream &stream : m_streams) {
        QStringList details{stream.request.source.host()};
        if (const qsizetype count = stream.request.subtitles.size(); count > 0)
            details.append(count == 1 ? tr("1 subtitle") : tr("%1 subtitles").arg(count));
        if (const qsizetype count = stream.request.audio.size(); count > 0)
            details.append(count == 1 ? tr("1 more audio track") : tr("%1 more audio tracks").arg(count));
        result.append(QVariantMap{{QStringLiteral("title"), stream.label.isEmpty() ? tr("Stream") : stream.label},
                                  {QStringLiteral("details"), details.join(QStringLiteral(" · "))}});
    }
    return result;
}

void ExtensionController::play(int stream)
{
    if (stream < 0 || stream >= m_streams.size())
        return;
    start({.source = m_source,
           .link = m_itemLink,
           .title = m_item->value(QStringLiteral("title")).toString(),
           .cover = m_item->value(QStringLiteral("cover")).toString(),
           .episodes = m_episodes,
           .episode = m_episode,
           .stream = m_streams.at(stream),
           .mayBeAnime = m_item->value(QStringLiteral("mayBeAnime")).toBool()});
}

void ExtensionController::start(const Playing &playing)
{
    ++m_neighbourRequest;
    m_playing = playing;
    const Episode &episode = m_playing.episodes.at(m_playing.episode);
    StreamRequest request = m_playing.stream.request;
    EpisodeLabel label = readEpisodeLabel(episode.title);
    if (m_playing.episodes.size() == 1 && label.number == 0)
        label.number = 1; // A film, or the first of a new series.
    request.episode = {.series = m_playing.title, .season = label.season, .number = label.number, .mayBeAnime = m_playing.mayBeAnime};
    for (const Episode &each : std::as_const(m_playing.episodes)) {
        if (const EpisodeLabel other = readEpisodeLabel(each.title); other.season == label.season)
            request.episode.last = std::max(request.episode.last, other.number);
    }
    request.subtitle = preferredSubtitle(request.subtitles);

    m_playingEpisode.clear();
    if (m_continueWatchingOn) {
        m_playingEpisode = episode.link;
        m_watching.removeIf([&](const Saved &entry) { return entry.source == m_playing.source.id && entry.link == m_playing.link; });
        m_watching.prepend({.source = m_playing.source.id,
                            .sourceName = m_playing.source.name,
                            .link = m_playing.link,
                            .title = m_playing.title,
                            .cover = m_playing.cover,
                            .episode = m_playing.episodes.size() == 1 ? QString() : episode.title, // Nothing for a film.
                            .episodeLink = episode.link,
                            .watched = false,
                            .at = QDateTime::currentMSecsSinceEpoch()});
        m_watching.resize(std::min(m_watching.size(), kMostWatching));
        saveSaved();
    }

    m_subtitleLabels.clear();
    for (const StreamRequest::Track &track : std::as_const(request.subtitles))
        m_subtitleLabels.append(track.label);
    emit playRequested(request);
}

int ExtensionController::neighbourOf(const QList<Episode> &episodes, int at, int step)
{
    if (at < 0 || at >= episodes.size())
        return -1;
    const EpisodeLabel seen = readEpisodeLabel(episodes.at(at).title);
    if (seen.number > 0) {
        // The nearest number, also across seasons. A list can have the same
        // number more than once, such as dubbed; the closest entry fits best.
        const auto place = [](const EpisodeLabel &label) { return std::pair(label.season, label.number); };
        int best = -1;
        for (int i = 0; i < episodes.size(); ++i) {
            const EpisodeLabel other = readEpisodeLabel(episodes.at(i).title);
            if (other.number == 0 || (other.season > 0) != (seen.season > 0)
                || !(step > 0 ? place(other) > place(seen) : place(other) < place(seen)))
                continue;
            if (best >= 0) {
                const auto chosen = place(readEpisodeLabel(episodes.at(best).title));
                const bool isNearer = step > 0 ? place(other) < chosen : place(other) > chosen;
                if (!isNearer && (place(other) != chosen || std::abs(i - at) >= std::abs(best - at)))
                    continue;
            }
            best = i;
        }
        return best;
    }
    // Otherwise the neighbour in the list, which has the oldest first.
    const int next = at + step;
    return next >= 0 && next < episodes.size() ? next : -1;
}

int ExtensionController::mostLike(const Stream &last, const QList<Stream> &streams)
{
    // Labels name the addon, the quality and often the release.
    const auto words = [](const Stream &stream) {
        static const QRegularExpression separators(QStringLiteral("[^\\p{L}\\p{N}]+"), QRegularExpression::UseUnicodePropertiesOption);
        const QStringList list = stream.label.toLower().split(separators, Qt::SkipEmptyParts);
        return QSet<QString>(list.cbegin(), list.cend()) << stream.request.source.host();
    };
    static const QRegularExpression quality(QStringLiteral("^(?:\\d{3,4}p|[248]k)$"));
    const auto weigh = [](const QSet<QString> &set) {
        double sum = 0;
        for (const QString &word : set)
            sum += quality.match(word).hasMatch() ? 4 : 1;
        return sum;
    };
    const QSet<QString> wanted = words(last);
    int best = -1;
    double bestScore = -1;
    for (int i = 0; i < streams.size(); ++i) {
        const QSet<QString> offered = words(streams.at(i));
        const double score = weigh(wanted & offered) / weigh(wanted | offered);
        if (score > bestScore) {
            best = i;
            bestScore = score;
        }
    }
    return best;
}

QString ExtensionController::neighbourTitle(int step) const
{
    const int at = neighbourOf(m_playing.episodes, m_playing.episode, step);
    return at < 0 ? QString() : streamTitle(m_playing.title, m_playing.episodes, at);
}

void ExtensionController::playNeighbour(int step)
{
    const int at = step == 0 ? m_playing.episode : neighbourOf(m_playing.episodes, m_playing.episode, step);
    if (at < 0)
        return;
    const int request = ++m_neighbourRequest;
    const QString title = streamTitle(m_playing.title, m_playing.episodes, at);
    const QString id = m_playing.source.id;
    if (!sourceFor(id)) {
        emit notice(tr("%1 is not installed any more.").arg(m_playing.source.name));
        return;
    }
    emit notice(tr("Loading %1").arg(title));
    hostOf(id).call(id, QStringLiteral("getVideoList"), {m_playing.episodes.at(at).link}, [this, request, at, title](const QJsonValue &result, const QString &error) {
        if (request != m_neighbourRequest)
            return;
        bool hasOther = false;
        const QList<Stream> streams = readStreams(result, title, hasOther);
        if (streams.isEmpty()) {
            emit notice(tr("%1 cannot be played: %2").arg(title, error.isEmpty() ? noStreamsText(hasOther) : error));
            return;
        }
        Playing next = m_playing;
        next.episode = at;
        next.stream = streams.at(mostLike(m_playing.stream, streams));
        start(next);
    });
}

void ExtensionController::setCurrent(const QUrl &source)
{
    if (source != m_playing.stream.request.source)
        ++m_neighbourRequest;
}

int ExtensionController::preferredSubtitle(const QList<StreamRequest::Track> &tracks) const
{
    if (tracks.isEmpty())
        return -1;
    const QString chosen = m_settings.value(kSubtitleKey).toString();
    if (chosen == u"off")
        return -1;
    const auto find = [&](const QString &name) {
        const auto found = std::ranges::find_if(tracks, [&](const StreamRequest::Track &track) {
            return !name.isEmpty() && track.label.startsWith(name, Qt::CaseInsensitive);
        });
        return found == tracks.cend() ? -1 : int(found - tracks.cbegin());
    };
    // The one chosen last time, then the language of Windows, then English.
    const QLocale system = QLocale::system();
    for (const QString &name : {chosen, QLocale::languageToString(system.language()), system.nativeLanguageName(), QStringLiteral("English")}) {
        if (const int index = find(name); index >= 0)
            return index;
    }
    return 0;
}

void ExtensionController::rememberSubtitle(const QString &label)
{
    // Only for streams of extensions, whose labels are known.
    if (m_subtitleLabels.isEmpty() || (!label.isEmpty() && !m_subtitleLabels.contains(label)))
        return;
    m_settings.setValue(kSubtitleKey, label.isEmpty() ? QStringLiteral("off") : label);
}

// --- Kept across plugins ---

QList<ExtensionController::Saved> ExtensionController::readSaved(const QJsonValue &list)
{
    QList<Saved> result;
    for (const QJsonValue &entry : list.toArray()) {
        Saved saved{.source = textOf(entry[u"source"]),
                    .sourceName = textOf(entry[u"sourceName"]),
                    .link = textOf(entry[u"link"]),
                    .title = textOf(entry[u"title"]),
                    .cover = pictureFrom(entry[u"cover"]),
                    .episode = textOf(entry[u"episode"]),
                    .episodeLink = textOf(entry[u"episodeLink"]),
                    .watched = entry[u"watched"].toBool(),
                    .at = qint64(entry[u"at"].toDouble())};
        if (!saved.source.isEmpty() && !saved.link.isEmpty())
            result.append(saved);
    }
    return result;
}

void ExtensionController::saveSaved()
{
    const auto write = [](const QList<Saved> &list) {
        QJsonArray result;
        for (const Saved &entry : list) {
            QJsonObject object{{QStringLiteral("source"), entry.source},
                               {QStringLiteral("sourceName"), entry.sourceName},
                               {QStringLiteral("link"), entry.link},
                               {QStringLiteral("title"), entry.title},
                               {QStringLiteral("cover"), entry.cover},
                               {QStringLiteral("at"), double(entry.at)}};
            if (!entry.episodeLink.isEmpty()) {
                object.insert(QStringLiteral("episode"), entry.episode);
                object.insert(QStringLiteral("episodeLink"), entry.episodeLink);
                object.insert(QStringLiteral("watched"), entry.watched);
            }
            result.append(object);
        }
        return result;
    };
    m_settings.setValue(kWatchingKey, write(m_watching));
    m_settings.setValue(kFavoritesKey, write(m_favorites));
    m_settings.save(); // Not only on closing: a crash must not lose them.
    emit savedChanged();
}

QVariantMap ExtensionController::savedRow(const Saved &entry) const
{
    const std::optional<ExtensionInfo> installed = sourceFor(entry.source);
    const bool available = installed.has_value();
    return {{QStringLiteral("source"), entry.source},
            {QStringLiteral("sourceName"), available ? installed->name : entry.sourceName},
            {QStringLiteral("link"), entry.link},
            {QStringLiteral("title"), entry.title},
            {QStringLiteral("cover"), entry.cover},
            {QStringLiteral("episode"), entry.episode},
            {QStringLiteral("watched"), entry.watched},
            {QStringLiteral("available"), available}};
}

void ExtensionController::setContinueWatchingOn(bool on)
{
    if (on == m_continueWatchingOn)
        return;
    m_continueWatchingOn = on;
    m_settings.setValue(kContinueWatchingOnKey, on);
    m_settings.save();
    emit savedChanged();
}

void ExtensionController::setFavoritesOn(bool on)
{
    if (on == m_favoritesOn)
        return;
    m_favoritesOn = on;
    m_settings.setValue(kFavoritesOnKey, on);
    m_settings.save();
    emit savedChanged();
}

QVariantList ExtensionController::watching() const
{
    if (!m_continueWatchingOn)
        return {};
    QVariantList result;
    for (const Saved &entry : m_watching)
        result.append(savedRow(entry));
    return result;
}

QVariantList ExtensionController::favorites() const
{
    if (!m_favoritesOn)
        return {};
    QVariantList result;
    for (const Saved &entry : m_favorites)
        result.append(savedRow(entry));
    return result;
}

bool ExtensionController::isFavorite() const
{
    return m_favoritesOn && m_item && std::ranges::any_of(m_favorites, [this](const Saved &entry) {
        return entry.source == m_source.id && entry.link == m_itemLink;
    });
}

void ExtensionController::openSaved(const QString &source, const QString &link)
{
    const auto same = [&](const Saved &entry) { return entry.source == source && entry.link == link; };
    const auto watched = m_continueWatchingOn ? std::ranges::find_if(m_watching, same) : m_watching.cend();
    const auto favorite = m_favoritesOn ? std::ranges::find_if(m_favorites, same) : m_favorites.cend();
    if (watched == m_watching.cend() && favorite == m_favorites.cend())
        return;
    const Saved &entry = watched != m_watching.cend() ? *watched : *favorite;
    if (!sourceFor(source)) {
        emit notice(isStremioAddon(source)
                        ? tr("%1 is not installed any more. Add it again in the Stremio plugin to open this title.")
                              .arg(entry.sourceName.isEmpty() ? tr("Its addon") : entry.sourceName)
                        : tr("%1 is not installed any more. Install it again in the Mangayomi plugin to open this title.")
                              .arg(entry.sourceName.isEmpty() ? tr("Its extension") : entry.sourceName));
        return;
    }
    const CatalogItem chosen{entry.title, entry.link, entry.cover};
    std::optional<Saved> resume;
    if (watched != m_watching.cend())
        resume = *watched;
    if (m_source.id != source)
        openSource(source);
    m_resume = resume;
    openLink(chosen);
}

int ExtensionController::resumeAt(const Saved &entry) const
{
    auto found = std::ranges::find_if(m_episodes, [&](const Episode &episode) { return episode.link == entry.episodeLink; });
    if (found == m_episodes.cend())
        found = std::ranges::find_if(m_episodes, [&](const Episode &episode) { return episode.title == entry.episode; });
    if (found == m_episodes.cend())
        return -1;
    const int at = int(found - m_episodes.cbegin());
    if (!entry.watched)
        return at;
    return neighbourOf(m_episodes, at, +1);
}

void ExtensionController::toggleFavorite()
{
    if (!m_favoritesOn || !m_item || m_itemLink.isEmpty())
        return;
    const auto same = [this](const Saved &entry) { return entry.source == m_source.id && entry.link == m_itemLink; };
    if (m_favorites.removeIf(same) == 0) {
        if (m_favorites.size() >= kMostFavorites) {
            emit notice(tr("The favorites are full. Remove some first."));
            return;
        }
        m_favorites.prepend({.source = m_source.id,
                             .sourceName = m_source.name,
                             .link = m_itemLink,
                             .title = m_item->value(QStringLiteral("title")).toString(),
                             .cover = m_item->value(QStringLiteral("cover")).toString(),
                             .at = QDateTime::currentMSecsSinceEpoch()});
    }
    saveSaved();
}

void ExtensionController::removeFavorite(const QString &source, const QString &link)
{
    if (m_favorites.removeIf([&](const Saved &entry) { return entry.source == source && entry.link == link; }) > 0)
        saveSaved();
}

void ExtensionController::forgetWatching(const QString &source, const QString &link)
{
    if (m_watching.removeIf([&](const Saved &entry) { return entry.source == source && entry.link == link; }) > 0)
        saveSaved();
}

void ExtensionController::episodeWatched(const StreamedEpisode &episode)
{
    for (qsizetype i = 0; i < m_watching.size(); ++i) {
        Saved &entry = m_watching[i];
        if (entry.source == m_playing.source.id && entry.link == m_playing.link && entry.episodeLink == m_playingEpisode
            && entry.title == episode.series) {
            if (entry.episode.isEmpty()) {
                m_watching.removeAt(i); // A film seen to the end has nothing to go on with.
            } else {
                entry.watched = true;
                entry.at = QDateTime::currentMSecsSinceEpoch();
            }
            m_playingEpisode.clear();
            saveSaved();
            return;
        }
    }
}

// --- Settings of an extension ---

void ExtensionController::setMangayomiOn(bool on)
{
    if (on == m_mangayomiOn)
        return;
    m_mangayomiOn = on;
    m_settings.setValue(kMangayomiOnKey, on);
    m_settings.save();
    if (!on)
        openSource({});
    emit catalogChanged();
}

void ExtensionController::setStremioOn(bool on)
{
    if (on == m_stremioOn)
        return;
    m_stremioOn = on;
    m_settings.setValue(kStremioOnKey, on);
    m_settings.save();
    if (!on && isStremioAddon(m_source.id))
        openSource({});
    emit catalogChanged();
}

void ExtensionController::addonsChanged()
{
    if (isStremioAddon(m_source.id)) {
        if (const std::optional<ExtensionInfo> addon = sourceFor(m_source.id); !addon)
            openSource({}); // Removed.
        else
            m_source = *addon; // Perhaps updated.
    }
    emit catalogChanged();
}

IExtensionHost &ExtensionController::hostOf(const QString &id) const
{
    return isStremioAddon(id) && m_addons ? *m_addons : m_host;
}

std::optional<ExtensionInfo> ExtensionController::sourceFor(const QString &id) const
{
    if (!isStremioAddon(id)) {
        const auto found = m_installed.constFind(id);
        return found == m_installed.cend() ? std::nullopt : std::optional(*found);
    }
    if (!m_addons)
        return std::nullopt;
    const QList<ExtensionInfo> addons = m_addons->installed();
    const auto found = std::ranges::find(addons, id, &ExtensionInfo::id);
    return found == addons.cend() ? std::nullopt : std::optional(*found);
}

void ExtensionController::loadOptions(const QString &id)
{
    const QString chosenId = id.isEmpty() ? m_source.id : id;
    const int request = ++m_optionsRequest;
    if (chosenId != m_optionsId) {
        m_optionsId = chosenId;
        m_options.clear();
        emit optionsChanged();
    }
    if (chosenId.isEmpty())
        return;
    hostOf(chosenId).call(chosenId, QStringLiteral("getSourcePreferences"), {}, [this, request, chosenId](const QJsonValue &result, const QString &) {
        if (request != m_optionsRequest || chosenId != m_optionsId)
            return; // An error only means that there are none.
        m_options.clear();
        const QJsonObject chosen = hostOf(chosenId).options(chosenId);
        for (const QJsonValue &entry : result.toArray()) {
            if (const std::optional<QVariantMap> option = readOption(entry.toObject(), chosen))
                m_options.append(*option);
        }
        emit optionsChanged();
    });
}

void ExtensionController::setOption(const QString &key, const QVariant &value)
{
    if (m_optionsId.isEmpty())
        return;
    hostOf(m_optionsId).setOption(m_optionsId, key, QJsonValue::fromVariant(value));
    for (QVariant &entry : m_options) {
        QVariantMap option = entry.toMap();
        if (option.value(QStringLiteral("key")).toString() == key) {
            option.insert(QStringLiteral("value"), value);
            entry = option;
        }
    }
    emit optionsChanged();
}

} // namespace tempest
