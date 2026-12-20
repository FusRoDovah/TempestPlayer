#include "Controllers/ExtensionController.h"

#include "Anime/EpisodeLabel.h"
#include "Settings/ISettingsStore.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSet>
#include <QUrlQuery>
#include <QVersionNumber>

#include <algorithm>

namespace tempest {
namespace {

const QString kRepositoriesKey = QStringLiteral("extensions.repositories");
const QString kSubtitleKey = QStringLiteral("extensions.subtitles"); ///< The label chosen last, or "off".

enum Role { TitleRole = Qt::UserRole, CoverRole };

/// A complete extension without a website: one film that is free to share.
const QString kExample = QStringLiteral(R"js(const mangayomiSources = [{ "name": "My plugin" }];

class DefaultExtension extends MProvider {
    // For loading pages:
    //   const answer = await new Client().get(this.source.baseUrl + "/list");
    //   const page = new Document(answer.body);      // for HTML
    //   const data = JSON.parse(answer.body);        // for JSON
    //   page.select("div.item a").map(a => ({ name: a.text, link: a.getHref }));

    get supportsLatest() { return false; }

    // The titles on the first page of the catalog.
    async getPopular(page) {
        return {
            list: [{ name: "Big Buck Bunny", link: "bunny", imageUrl: "" }],
            hasNextPage: false
        };
    }

    async getLatestUpdates(page) { return this.getPopular(page); }

    async search(query, page, filters) {
        const all = await this.getPopular(page);
        all.list = all.list.filter(item => item.name.toLowerCase().includes(query.toLowerCase()));
        return all;
    }

    // One title. The link is the one from the list above.
    async getDetail(link) {
        return {
            description: "A short film by the Blender Foundation (CC BY 3.0).",
            status: 1, // 0 = ongoing, 1 = completed
            genre: ["Animation"],
            chapters: [{ name: "Episode 1", url: "https://archive.org/download/BigBuckBunny_124/Content/big_buck_bunny_720p_surround.mp4" }]
        };
    }

    // The streams of an episode. The url is the one from the episode.
    async getVideoList(url) {
        return [{ url: url, originalUrl: url, quality: "720p", headers: {} }];
    }

    getFilterList() { return []; }
    getSourcePreferences() { return []; }
}
)js");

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

ExtensionController::ExtensionController(IExtensionHost &host, ISettingsStore &settings, QObject *parent)
    : QObject(parent), m_host(host), m_settings(settings)
{
    for (const QJsonValue &address : settings.value(kRepositoriesKey).toArray())
        m_addresses.append(address.toString());
    for (const ExtensionInfo &extension : host.installed())
        m_installed.insert(extension.id, extension);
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

QVariantList ExtensionController::extensions() const
{
    QMap<QString, ExtensionInfo> all = m_installed;
    for (const Repository &repository : m_repositories) {
        for (const ExtensionInfo &extension : repository.index.extensions) {
            if (!all.contains(extension.id))
                all.insert(extension.id, *listed(extension.id));
        }
    }
    QList<ExtensionInfo> sorted = all.values();
    const QStringList words = m_searchText.split(u' ', Qt::SkipEmptyParts);
    QSet<QString> fromRepository;
    if (const auto repository = m_repositories.constFind(m_repositoryFilter); repository != m_repositories.cend()) {
        for (const ExtensionInfo &extension : repository->index.extensions)
            fromRepository.insert(extension.id);
    }
    sorted.removeIf([&](const ExtensionInfo &extension) {
        if (m_repositoryFilter == u"own" ? !extension.own : !m_repositoryFilter.isEmpty() && !fromRepository.contains(extension.id))
            return true;
        const QString text = extension.name + u'\n' + extension.language + u'\n' + extension.website;
        return !std::ranges::all_of(words, [&](const QString &word) { return text.contains(word, Qt::CaseInsensitive); });
    });
    std::ranges::stable_sort(sorted, [this](const ExtensionInfo &a, const ExtensionInfo &b) {
        const bool first = m_installed.contains(a.id);
        return first != m_installed.contains(b.id) ? first : a.name.localeAwareCompare(b.name) < 0;
    });
    QVariantList result;
    for (const ExtensionInfo &extension : std::as_const(sorted)) {
        const bool installed = m_installed.contains(extension.id);
        const ExtensionInfo *offered = installed ? listed(extension.id) : nullptr;
        result.append(QVariantMap{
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
        });
    }
    return result;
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
            {QStringLiteral("script"), isNew ? kExample : m_host.script(id)}};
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
    for (const ExtensionInfo &extension : m_host.installed()) {
        const QString text = extension.language.isEmpty() ? extension.name
                                                          : QStringLiteral("%1 (%2)").arg(extension.name, extension.language);
        result.append(QVariantMap{{QStringLiteral("value"), extension.id}, {QStringLiteral("text"), text}});
    }
    return result;
}

void ExtensionController::openSource(const QString &id)
{
    const int request = ++m_sourceRequest;
    m_source = m_installed.value(id);
    m_hasLatest = false;
    m_options.clear();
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
    m_host.call(id, QStringLiteral("supportsLatest"), {}, [this, request](const QJsonValue &result, const QString &error) {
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
        m_host.call(m_source.id, QStringLiteral("search"), {m_query, page, QJsonArray()}, done);
    else
        m_host.call(m_source.id, m_listing == Latest ? QStringLiteral("getLatestUpdates") : QStringLiteral("getPopular"), {page}, done);
}

void ExtensionController::clearItem()
{
    ++m_itemRequest;
    m_item.reset();
    m_episodes.clear();
    emit itemChanged();
    clearStreams();
}

void ExtensionController::closeItem()
{
    if (m_item)
        clearItem();
}

void ExtensionController::openItem(int row)
{
    if (row < 0 || row >= m_results.items().size())
        return;
    clearItem();
    const CatalogItem chosen = m_results.items().at(row);
    m_item = QVariantMap{{QStringLiteral("title"), chosen.title},
                         {QStringLiteral("cover"), chosen.cover},
                         {QStringLiteral("loading"), true}};
    emit itemChanged();
    const int request = m_itemRequest;
    m_host.call(m_source.id, QStringLiteral("getDetail"), {chosen.link}, [this, request, chosen](const QJsonValue &result, const QString &error) {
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
            m_episodes.append({either(textOf(entry[u"name"]), tr("Episode %1").arg(m_episodes.size() + 1)), details.join(QStringLiteral(" · ")), link});
        }
        emit itemChanged();
        if (m_episodes.size() == 1)
            openEpisode(0); // A film.
    });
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
    const QString series = m_item->value(QStringLiteral("title")).toString();
    const QString title = m_episodes.size() == 1 || chosen.title.contains(series, Qt::CaseInsensitive)
        ? (m_episodes.size() == 1 ? series : chosen.title)
        : QStringLiteral("%1 - %2").arg(series, chosen.title);
    m_host.call(m_source.id, QStringLiteral("getVideoList"), {chosen.link}, [this, request, title](const QJsonValue &result, const QString &error) {
        if (request != m_streamsRequest)
            return;
        m_streamsLoading = false;
        m_streamsError = error;
        bool hasOther = false;
        const auto readTracks = [this](const QJsonValue &list) {
            QList<StreamRequest::Track> tracks;
            for (const QJsonValue &entry : list.toArray()) {
                const QString file = textOf(entry[u"file"]);
                if (const QUrl source = webAddress(file); source.isValid())
                    tracks.append({.source = source, .label = textOf(entry[u"label"])});
                else if (isSubtitleText(file))
                    tracks.append({.source = {}, .label = textOf(entry[u"label"]), .text = withCueBreaks(file)});
            }
            return tracks;
        };
        for (const QJsonValue &entry : result.toArray()) {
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
            if (!std::ranges::any_of(m_streams, isSame))
                m_streams.append(stream);
        }
        if (m_streamsError.isEmpty() && m_streams.isEmpty())
            m_streamsError = hasOther ? tr("This is only offered as a torrent, which TempestPlayer cannot play.")
                                      : tr("The extension found no streams.");
        emit streamsChanged();
    });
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
    m_subtitleLabels.clear();
    if (stream < 0 || stream >= m_streams.size())
        return;
    StreamRequest request = m_streams.at(stream).request;
    EpisodeLabel label = readEpisodeLabel(m_episodes.at(m_episode).title);
    if (m_episodes.size() == 1 && label.number == 0)
        label.number = 1; // A film, or the first of a new series.
    request.episode = {.series = m_item->value(QStringLiteral("title")).toString(), .season = label.season, .number = label.number};
    for (const Episode &episode : std::as_const(m_episodes)) {
        if (const EpisodeLabel other = readEpisodeLabel(episode.title); other.season == label.season)
            request.episode.last = std::max(request.episode.last, other.number);
    }
    request.subtitle = preferredSubtitle(request.subtitles);
    m_subtitleLabels.clear();
    for (const StreamRequest::Track &track : std::as_const(request.subtitles))
        m_subtitleLabels.append(track.label);
    emit playRequested(request);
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

// --- Settings of an extension ---

void ExtensionController::loadOptions()
{
    if (m_source.id.isEmpty())
        return;
    const int request = m_sourceRequest;
    m_host.call(m_source.id, QStringLiteral("getSourcePreferences"), {}, [this, request](const QJsonValue &result, const QString &) {
        if (request != m_sourceRequest)
            return; // An error only means that there are none.
        m_options.clear();
        const QJsonObject chosen = m_host.options(m_source.id);
        for (const QJsonValue &entry : result.toArray()) {
            if (const std::optional<QVariantMap> option = readOption(entry.toObject(), chosen))
                m_options.append(*option);
        }
        emit optionsChanged();
    });
}

void ExtensionController::setOption(const QString &key, const QVariant &value)
{
    if (m_source.id.isEmpty())
        return;
    m_host.setOption(m_source.id, key, QJsonValue::fromVariant(value));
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
