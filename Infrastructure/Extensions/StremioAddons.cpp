#include "StremioAddons.h"

#include "Anime/AnimeMatch.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QHostAddress>
#include <QJsonDocument>
#include <QLocale>
#include <QLoggingCategory>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QTimer>

#include <algorithm>
#include <chrono>
#include <climits>

using namespace std::chrono_literals;

namespace tempest {
namespace {

Q_LOGGING_CATEGORY(lcStremio, "tempest.extensions.stremio")

constexpr qint64 kLargestAnswer = 16 * 1024 * 1024;
constexpr qsizetype kMostPreviews = 5000;
constexpr int kUnknownPageSize = 100;
constexpr int kMostSubtitlesPerLanguage = 3;
constexpr qsizetype kMostSubtitles = 40;
constexpr qsizetype kLongestLabel = 140;

const QString kManifestEnding = QStringLiteral("/manifest.json");

/// Answers must not be changed on their way here. Only a server on this
/// computer, such as Stremio's own, may do without encryption.
bool isSafe(const QUrl &address)
{
    return address.scheme() == u"https"
        || (address.scheme() == u"http" && (address.host() == u"localhost" || QHostAddress(address.host()).isLoopback()));
}

QString textOf(const QJsonValue &value)
{
    return value.toVariant().toString().trimmed();
}

/// Resources are names, or objects that also name the types and IDs.
QString resourceName(const QJsonValue &resource)
{
    return resource.isObject() ? resource[u"name"].toString() : resource.toString();
}

QStringList stringsOf(const QJsonValue &value)
{
    QStringList result;
    for (const QJsonValue &entry : value.toArray())
        result.append(entry.toString());
    return result;
}

/// "type/id", split at the first slash: IDs may have more.
std::pair<QString, QString> splitLink(const QString &link)
{
    const qsizetype slash = link.indexOf(u'/');
    return slash > 0 ? std::pair{link.first(slash), link.sliced(slash + 1)} : std::pair{QString(), QString()};
}

QString encoded(const QString &text)
{
    return QString::fromLatin1(QUrl::toPercentEncoding(text));
}

/// Such as "English" for "eng" or "en"; the code itself if unknown.
QString languageName(const QString &code)
{
    const QLocale::Language language = QLocale::codeToLanguage(code.trimmed(), QLocale::AnyLanguageCode);
    if (language == QLocale::AnyLanguage || language == QLocale::C)
        return code.trimmed().isEmpty() ? StremioAddons::tr("Unknown") : code.trimmed();
    return QLocale::languageToString(language);
}

QString shortened(QString text)
{
    text = text.simplified();
    return text.size() > kLongestLabel ? text.first(kLongestLabel - 1) + u'…' : text;
}

/// What the list of a catalog says about a title, as extensions say it.
QJsonObject listEntry(const QJsonObject &meta)
{
    return {{QStringLiteral("name"), textOf(meta[u"name"])},
            {QStringLiteral("imageUrl"), textOf(meta[u"poster"])},
            {QStringLiteral("link"), textOf(meta[u"type"]) + u'/' + textOf(meta[u"id"])}};
}

/// The names that links of one category point to, such as "Genres".
QStringList linkNames(const QJsonObject &meta, const QString &category)
{
    QStringList result;
    for (const QJsonValue &link : meta[u"links"].toArray()) {
        if (link[u"category"].toString() == category)
            result.append(textOf(link[u"name"]));
    }
    return result;
}

QString millisecondsOf(const QJsonValue &released)
{
    const QDateTime when = QDateTime::fromString(released.toString(), Qt::ISODateWithMs);
    return when.isValid() ? QString::number(when.toMSecsSinceEpoch()) : QString();
}

/// The details of a title, as extensions give them.
QJsonObject detailOf(const QJsonObject &meta, const QString &type, const QString &id)
{
    QStringList genres = stringsOf(meta[u"genres"]);
    if (genres.isEmpty())
        genres = linkNames(meta, QStringLiteral("Genres"));
    QStringList directors = stringsOf(meta[u"director"]);
    if (directors.isEmpty())
        directors = linkNames(meta, QStringLiteral("Directors"));

    struct Video {
        int season;
        int episode;
        QJsonObject entry;
    };
    QList<Video> videos;
    for (const QJsonValue &value : meta[u"videos"].toArray()) {
        const QString videoId = textOf(value[u"id"]);
        if (videoId.isEmpty())
            continue;
        const QString title = textOf(value[u"title"]).isEmpty() ? textOf(value[u"name"]) : textOf(value[u"title"]);
        const bool numbered = value[u"season"].isDouble() && (value[u"episode"].isDouble() || value[u"number"].isDouble());
        const int season = value[u"season"].toInt();
        const int episode = value[u"episode"].isDouble() ? value[u"episode"].toInt() : value[u"number"].toInt();
        QString name = title;
        if (numbered && season > 0)
            name = QStringLiteral("S%1 E%2").arg(season).arg(episode) + (title.isEmpty() ? QString() : QStringLiteral(" · ") + title);
        else if (numbered)
            name = StremioAddons::tr("Special %1").arg(episode) + (title.isEmpty() ? QString() : QStringLiteral(" · ") + title);
        if (name.isEmpty())
            name = StremioAddons::tr("Episode %1").arg(videos.size() + 1);
        videos.append({numbered ? season : -1, episode,
                       {{QStringLiteral("name"), name},
                        {QStringLiteral("url"), type + u'/' + videoId},
                        {QStringLiteral("dateUpload"), millisecondsOf(value[u"released"])}}});
    }
    // By season and episode; specials after the seasons, anything else as listed.
    std::ranges::stable_sort(videos, [](const Video &a, const Video &b) {
        const auto key = [](const Video &video) { return std::pair(video.season == 0 ? INT_MAX : video.season, video.episode); };
        return a.season >= 0 && b.season >= 0 && key(a) < key(b);
    });
    QJsonArray episodes;
    for (const Video &video : std::as_const(videos))
        episodes.append(video.entry);
    if (episodes.isEmpty()) {
        // A film, or anything else that is one video.
        const QString videoId = textOf(meta[u"behaviorHints"][u"defaultVideoId"]);
        episodes.append(QJsonObject{{QStringLiteral("name"), textOf(meta[u"name"]).isEmpty() ? StremioAddons::tr("Film") : textOf(meta[u"name"])},
                                    {QStringLiteral("url"), type + u'/' + (videoId.isEmpty() ? id : videoId)}});
    }
    static const QRegularExpression imdb(QStringLiteral("^tt\\d+$"));
    QString description = textOf(meta[u"description"]);
    if (const QString when = textOf(meta[u"releaseInfo"]); !when.isEmpty())
        description = description.isEmpty() ? when : when + QStringLiteral(" · ") + description;
    return {{QStringLiteral("name"), textOf(meta[u"name"])},
            {QStringLiteral("imageUrl"), textOf(meta[u"poster"]).isEmpty() ? textOf(meta[u"background"]) : textOf(meta[u"poster"])},
            {QStringLiteral("description"), description},
            {QStringLiteral("genre"), QJsonArray::fromStringList(genres)},
            {QStringLiteral("author"), directors.join(QStringLiteral(", "))},
            {QStringLiteral("imdb"), imdb.match(id).hasMatch() ? id : QString()},
            {QStringLiteral("isFilm"), type == u"movie"},
            {QStringLiteral("mayBeAnime"), StremioAddons::mayBeAnime(id, genres, textOf(meta[u"country"]))},
            {QStringLiteral("episodes"), episodes}};
}

/// Subtitles as extensions give them, at most a few of each language.
QJsonArray subtitleTracks(const QJsonArray &subtitles, QSet<QString> &seen, QHash<QString, int> &perLanguage, qsizetype &count)
{
    QJsonArray result;
    for (const QJsonValue &subtitle : subtitles) {
        const QUrl url(textOf(subtitle[u"url"]));
        if (count >= kMostSubtitles || !(url.scheme() == u"https" || url.scheme() == u"http") || seen.contains(url.toString()))
            continue;
        const QString language = languageName(textOf(subtitle[u"lang"]));
        int &same = perLanguage[language];
        if (same >= kMostSubtitlesPerLanguage)
            continue;
        ++same;
        ++count;
        seen.insert(url.toString());
        result.append(QJsonObject{{QStringLiteral("file"), url.toString()},
                                  {QStringLiteral("label"), same == 1 ? language : QStringLiteral("%1 %2").arg(language).arg(same)}});
    }
    return result;
}

/// A stream as extensions give it; nothing for those TempestPlayer cannot
/// tell apart from websites, such as YouTube videos and external links.
std::optional<QJsonObject> streamEntry(const QJsonObject &stream, const QString &addonName)
{
    QString url = textOf(stream[u"url"]);
    if (url.isEmpty() && !textOf(stream[u"infoHash"]).isEmpty())
        url = QStringLiteral("magnet:?xt=urn:btih:") + textOf(stream[u"infoHash"]); // Only to say that it is a torrent.
    if (url.isEmpty())
        return std::nullopt;
    const QString name = textOf(stream[u"name"]).simplified();
    QString about = textOf(stream[u"description"]);
    if (about.isEmpty())
        about = textOf(stream[u"title"]);
    // Torrent addons put the size on a later line; it tells releases apart.
    static const QRegularExpression size(QStringLiteral("\\b\\d+(?:[.,]\\d+)?\\s?[KMGT]i?B\\b"));
    const QString firstLine = about.section(u'\n', 0, 0, QString::SectionSkipEmpty);
    const QString sizeText = size.match(about).captured();
    about = firstLine;
    QStringList label{name.isEmpty() ? addonName : name, about};
    if (!sizeText.isEmpty() && !firstLine.contains(sizeText))
        label.append(sizeText);
    label.removeAll(QString());
    QJsonObject headers;
    const QJsonObject request = stream[u"behaviorHints"][u"proxyHeaders"][u"request"].toObject();
    for (auto header = request.begin(); header != request.end(); ++header)
        headers.insert(header.key(), textOf(header.value()));
    return QJsonObject{{QStringLiteral("url"), url},
                       {QStringLiteral("quality"), shortened(label.join(QStringLiteral(" · ")))},
                       {QStringLiteral("headers"), headers}};
}

/// Stremio's own addon for catalogs and details of IMDb titles. Stremio always
/// has it, so other addons leave searching and episodes to it.
const ExtensionInfo &cinemeta()
{
    static const ExtensionInfo addon{
        .id = kStremioPrefix + QStringLiteral("cinemeta"),
        .name = QStringLiteral("Cinemeta"),
        .code = QUrl(QStringLiteral("https://v3-cinemeta.strem.io/manifest.json")),
        .entry = QJsonDocument::fromJson(R"({"resources": ["catalog", "meta"], "types": ["movie", "series"], "idPrefixes": ["tt"],
            "catalogs": [{"type": "movie", "id": "top", "extra": [{"name": "search"}, {"name": "skip"}]},
                         {"type": "series", "id": "top", "extra": [{"name": "search"}, {"name": "skip"}]}]})").object(),
    };
    return addon;
}

} // namespace

StremioAddons::StremioAddons(const QString &folder, Fetch fetch, QObject *parent)
    : QObject(parent), m_file(folder.isEmpty() ? QString() : QDir(folder).filePath(QStringLiteral("addons.json"))), m_fetch(std::move(fetch))
{
    if (!m_fetch)
        m_network = new QNetworkAccessManager(this);
    load();
}

StremioAddons::~StremioAddons()
{
    *m_alive = false;
}

QList<ExtensionInfo> StremioAddons::installed() const
{
    return m_addons;
}

void StremioAddons::fetchIndex(const QUrl &manifest, IndexDone done)
{
    download(manifest, [manifest, done = std::move(done)](const QByteArray &data, const QString &error) {
        if (!error.isEmpty())
            return done({}, error);
        QString problem;
        const std::optional<ExtensionInfo> addon = readManifest(data, manifest, &problem);
        done(addon ? ExtensionIndex{{*addon}, 0} : ExtensionIndex{}, problem);
    });
}

bool StremioAddons::mayBeAnime(const QString &id, const QStringList &genres, const QString &country)
{
    // Others, such as "kitsu:", are of anime addons.
    if (!id.startsWith(u"tt") && !id.startsWith(u"tmdb:"))
        return true;
    // In several languages, such as "Animación".
    if (!genres.isEmpty() && std::ranges::none_of(genres, [](const QString &genre) { return genre.contains(u"anim", Qt::CaseInsensitive); }))
        return false;
    return country.isEmpty() || isAnimeCountry(country);
}

std::optional<ExtensionInfo> StremioAddons::readManifest(const QByteArray &json, const QUrl &address, QString *error)
{
    const auto fail = [error](const QString &text) {
        if (error)
            *error = text;
        return std::nullopt;
    };
    const QJsonObject manifest = QJsonDocument::fromJson(json).object();
    const QString name = textOf(manifest[u"name"]);
    if (textOf(manifest[u"id"]).isEmpty() || name.isEmpty() || manifest[u"resources"].toArray().isEmpty())
        return fail(tr("This address has no Stremio addon."));
    if (manifest[u"behaviorHints"][u"configurationRequired"].toBool())
        return fail(tr("%1 has to be set up on its website first. Add the address it gives you then.").arg(name));
    const QString transport = address.toString();
    return ExtensionInfo{
        .id = kStremioPrefix + QString::fromLatin1(QCryptographicHash::hash(transport.toUtf8(), QCryptographicHash::Sha1).toHex().first(16)),
        .name = name,
        .language = {},
        .version = textOf(manifest[u"version"]),
        .website = transport.chopped(transport.endsWith(kManifestEnding) ? kManifestEnding.size() : 0),
        .icon = textOf(manifest[u"logo"]),
        .code = address,
        .adult = manifest[u"behaviorHints"][u"adult"].toBool(),
        .own = false,
        .entry = manifest,
    };
}

bool StremioAddons::provides(const QJsonObject &manifest, const QString &resource, const QString &type, const QString &id)
{
    for (const QJsonValue &entry : manifest[u"resources"].toArray()) {
        if (resourceName(entry) != resource)
            continue;
        // A resource may narrow down what the manifest says.
        const QJsonValue types = entry.isObject() && entry[u"types"].isArray() ? entry[u"types"] : manifest[u"types"];
        const QJsonValue prefixes = entry.isObject() && entry[u"idPrefixes"].isArray() ? entry[u"idPrefixes"] : manifest[u"idPrefixes"];
        if (!stringsOf(types).contains(type))
            continue;
        const QStringList allowed = stringsOf(prefixes);
        if (!prefixes.isArray() || std::ranges::any_of(allowed, [&](const QString &prefix) { return id.startsWith(prefix); }))
            return true;
    }
    return false;
}

void StremioAddons::install(const ExtensionInfo &addon, InstallDone done)
{
    const auto known = std::ranges::find(m_addons, addon.id, &ExtensionInfo::id);
    if (known != m_addons.end())
        *known = addon; // An update keeps its place.
    else
        m_addons.append(addon);
    save();
    QTimer::singleShot(0, this, [done = std::move(done)] { done({}); });
}

void StremioAddons::remove(const QString &id)
{
    if (m_addons.removeIf([&](const ExtensionInfo &addon) { return addon.id == id; }) > 0)
        save();
}

void StremioAddons::call(const QString &id, const QString &method, const QJsonArray &arguments, CallDone done)
{
    const ExtensionInfo *addon = find(id);
    if (!addon)
        return answerLater(std::move(done), {}, tr("This addon is not installed."));
    if (method == u"supportsLatest")
        return answerLater(std::move(done), false);
    if (method == u"getSourcePreferences")
        return answerLater(std::move(done), QJsonArray());
    if (method == u"getPopular" || method == u"getLatestUpdates")
        return list(*addon, Listing::Browse, {}, std::max(1, arguments.at(0).toInt(1)), std::move(done));
    if (method == u"search")
        return list(*addon, Listing::Search, arguments.at(0).toString().trimmed(), std::max(1, arguments.at(1).toInt(1)), std::move(done));
    if (method == u"getDetail")
        return detail(*addon, arguments.at(0).toString(), std::move(done));
    if (method == u"getVideoList")
        return videos(arguments.at(0).toString(), std::move(done));
    answerLater(std::move(done), {}, tr("Stremio addons cannot do this."));
}

QList<StremioAddons::Catalog> StremioAddons::catalogs(const QJsonObject &manifest, Listing listing)
{
    QList<Catalog> result;
    QSet<QString> types;
    for (const QJsonValue &entry : manifest[u"catalogs"].toArray()) {
        QStringList extras = stringsOf(entry[u"extraSupported"]);
        QStringList required = stringsOf(entry[u"extraRequired"]);
        for (const QJsonValue &extra : entry[u"extra"].toArray()) {
            extras.append(extra[u"name"].toString());
            if (extra[u"isRequired"].toBool())
                required.append(extra[u"name"].toString());
        }
        const Catalog catalog{textOf(entry[u"type"]), textOf(entry[u"id"]), extras.contains(QStringLiteral("skip"))};
        if (catalog.type.isEmpty() || catalog.id.isEmpty())
            continue;
        if (listing == Listing::Search) {
            if (extras.contains(QStringLiteral("search")) && std::ranges::all_of(required, [](const QString &name) { return name == u"search"; }))
                result.append(catalog);
        } else if (required.isEmpty() && !types.contains(catalog.type)) {
            types.insert(catalog.type); // The first of each type, which is the main one.
            result.append(catalog);
        }
    }
    return result;
}

void StremioAddons::list(const ExtensionInfo &addon, Listing listing, const QString &query, int page, CallDone done)
{
    struct Gathered {
        QList<QJsonArray> lists;
        QStringList errors;
        bool more = false;
        qsizetype left = 0;
        CallDone done;
    };
    auto gathered = std::make_shared<Gathered>();
    gathered->done = std::move(done);
    // Where to look: the addon's own catalogs. One that cannot search leaves it
    // to the installed addons that can, else to Cinemeta, as Stremio does, for
    // the types it has streams of.
    QList<std::pair<ExtensionInfo, Catalog>> chosen;
    for (const Catalog &catalog : catalogs(addon.entry, listing))
        chosen.append({addon, catalog});
    if (chosen.isEmpty() && listing == Listing::Search) {
        const QStringList types = stringsOf(addon.entry[u"types"]);
        QList<ExtensionInfo> others = m_addons;
        others.removeIf([&](const ExtensionInfo &other) { return other.id == addon.id; });
        for (const QList<ExtensionInfo> &candidates : {others, QList<ExtensionInfo>{cinemeta()}}) {
            for (const ExtensionInfo &other : candidates) {
                for (const Catalog &catalog : catalogs(other.entry, listing)) {
                    if (types.contains(catalog.type))
                        chosen.append({other, catalog});
                }
            }
            if (!chosen.isEmpty())
                break;
        }
    }
    QList<std::pair<Catalog, QUrl>> requests;
    QStringList keys;
    for (const auto &[source, catalog] : std::as_const(chosen)) {
        const QString key = source.id + u'\n' + catalog.type + u'\n' + catalog.id + u'\n' + query;
        QStringList extra;
        if (listing == Listing::Search)
            extra.append(QStringLiteral("search=") + encoded(query));
        if (page > 1) {
            if (!catalog.canSkip)
                continue;
            extra.append(QStringLiteral("skip=%1").arg((page - 1) * m_pageSizes.value(key, kUnknownPageSize)));
        }
        requests.append({catalog, resourceAddress(source, QStringLiteral("catalog"), catalog.type, catalog.id, extra)});
        keys.append(key);
    }
    if (requests.isEmpty()) {
        const QString error = page > 1 || listing == Listing::Browse ? QString() : tr("%1 cannot search.").arg(addon.name);
        return answerLater(std::move(gathered->done), QJsonObject{{QStringLiteral("list"), QJsonArray()}, {QStringLiteral("hasNextPage"), false}}, error);
    }
    gathered->lists.resize(requests.size());
    gathered->left = requests.size();
    for (qsizetype i = 0; i < requests.size(); ++i) {
        const Catalog &catalog = requests.at(i).first;
        const QUrl &address = requests.at(i).second;
        const QString key = keys.at(i);
        fetchJson(address, [this, gathered, i, key, page, canSkip = catalog.canSkip](const QJsonObject &answer, const QString &error) {
            const QJsonArray metas = answer[u"metas"].toArray();
            if (!error.isEmpty())
                gathered->errors.append(error);
            gathered->lists[i] = metas;
            if (page == 1 && !metas.isEmpty())
                m_pageSizes.insert(key, int(metas.size()));
            gathered->more = gathered->more || (canSkip && !metas.isEmpty());
            if (--gathered->left > 0)
                return;
            // One of each catalog in turn, so that films and series mix.
            QJsonArray list;
            if (m_previews.size() > kMostPreviews)
                m_previews.clear();
            for (qsizetype at = 0;; ++at) {
                bool any = false;
                for (const QJsonArray &each : std::as_const(gathered->lists)) {
                    if (at >= each.size())
                        continue;
                    any = true;
                    const QJsonObject meta = each.at(at).toObject();
                    const QJsonObject entry = listEntry(meta);
                    if (textOf(meta[u"id"]).isEmpty() || textOf(meta[u"type"]).isEmpty())
                        continue;
                    m_previews.insert(entry[u"link"].toString(), meta);
                    list.append(entry);
                }
                if (!any)
                    break;
            }
            const bool failed = gathered->errors.size() == gathered->lists.size();
            gathered->done(QJsonObject{{QStringLiteral("list"), list}, {QStringLiteral("hasNextPage"), gathered->more}},
                           failed ? gathered->errors.constFirst() : QString());
        });
    }
}

void StremioAddons::detail(const ExtensionInfo &addon, const QString &link, CallDone done)
{
    const QString type = splitLink(link).first;
    const QString id = splitLink(link).second;
    if (type.isEmpty())
        return answerLater(std::move(done), {}, tr("This is no title of a Stremio addon."));
    // The addon that listed it, otherwise the first that knows it, otherwise
    // Stremio's own Cinemeta for IMDb titles, as in Stremio, where it is always
    // there. Stream addons need its episodes: they answer per episode.
    const ExtensionInfo *source = provides(addon.entry, QStringLiteral("meta"), type, id) ? &addon : nullptr;
    for (qsizetype i = 0; !source && i < m_addons.size(); ++i) {
        if (provides(m_addons.at(i).entry, QStringLiteral("meta"), type, id))
            source = &m_addons.at(i);
    }
    if (!source && id.startsWith(u"tt") && (type == u"movie" || type == u"series"))
        source = &cinemeta();
    const QJsonObject preview = m_previews.value(link);
    // What the catalog said, when nothing has details. A series then has no episodes to offer.
    const auto fromPreview = [type, id, preview]() -> std::pair<QJsonValue, QString> {
        if (preview.isEmpty())
            return {{}, tr("No installed addon has details of this title. Add one that does, such as Cinemeta.")};
        QJsonObject detail = detailOf(preview, type, id);
        if (type == u"movie")
            return {detail, {}};
        detail.insert(QStringLiteral("episodes"), QJsonArray());
        return {detail, tr("No installed addon lists the episodes of this. Add one with details, such as Cinemeta.")};
    };
    if (!source) {
        const auto [result, error] = fromPreview();
        return answerLater(std::move(done), result, error);
    }
    fetchJson(resourceAddress(*source, QStringLiteral("meta"), type, id),
              [type, id, fromPreview, done = std::move(done)](const QJsonObject &answer, const QString &) {
        const QJsonObject meta = answer[u"meta"].toObject();
        if (!meta.isEmpty())
            return done(detailOf(meta, type, id), {});
        const auto [result, error] = fromPreview();
        done(result, error);
    });
}

void StremioAddons::videos(const QString &link, CallDone done)
{
    const QString type = splitLink(link).first;
    const QString id = splitLink(link).second;
    if (type.isEmpty())
        return answerLater(std::move(done), {}, tr("This is no video of a Stremio addon."));
    struct Gathered {
        QList<QJsonArray> streams; ///< By addon, as they answered.
        QStringList names;
        QJsonArray subtitles;
        QStringList errors;
        qsizetype left = 0;
        CallDone done;
    };
    auto gathered = std::make_shared<Gathered>();
    gathered->done = std::move(done);
    QList<std::pair<qsizetype, QUrl>> requests; // -1 for subtitles.
    for (const ExtensionInfo &addon : std::as_const(m_addons)) {
        if (provides(addon.entry, QStringLiteral("stream"), type, id)) {
            requests.append({gathered->streams.size(), resourceAddress(addon, QStringLiteral("stream"), type, id)});
            gathered->streams.append(QJsonArray());
            gathered->names.append(addon.name);
        }
        if (provides(addon.entry, QStringLiteral("subtitles"), type, id))
            requests.append({-1, resourceAddress(addon, QStringLiteral("subtitles"), type, id)});
    }
    if (gathered->streams.isEmpty())
        return answerLater(std::move(gathered->done), QJsonArray(), tr("No installed addon offers streams for this. Add one that does."));
    gathered->left = requests.size();
    for (const auto &request : std::as_const(requests)) {
        fetchJson(request.second, [gathered, index = request.first](const QJsonObject &answer, const QString &error) {
            if (index < 0) {
                for (const QJsonValue &subtitle : answer[u"subtitles"].toArray())
                    gathered->subtitles.append(subtitle);
            } else {
                gathered->streams[index] = answer[u"streams"].toArray();
                if (!error.isEmpty())
                    gathered->errors.append(QStringLiteral("%1: %2").arg(gathered->names.at(index), error));
            }
            if (--gathered->left > 0)
                return;
            QJsonArray result;
            for (qsizetype addon = 0; addon < gathered->streams.size(); ++addon) {
                for (const QJsonValue &value : std::as_const(gathered->streams[addon])) {
                    const QJsonObject stream = value.toObject();
                    std::optional<QJsonObject> entry = streamEntry(stream, gathered->names.at(addon));
                    if (!entry)
                        continue;
                    // Its own subtitles first, then those of the subtitle addons.
                    QSet<QString> seen;
                    QHash<QString, int> perLanguage;
                    qsizetype count = 0;
                    QJsonArray tracks = subtitleTracks(stream[u"subtitles"].toArray(), seen, perLanguage, count);
                    for (const QJsonValue &track : subtitleTracks(gathered->subtitles, seen, perLanguage, count))
                        tracks.append(track);
                    entry->insert(QStringLiteral("subtitles"), tracks);
                    result.append(*entry);
                }
            }
            const bool failed = result.isEmpty() && !gathered->errors.isEmpty();
            gathered->done(result, failed ? gathered->errors.join(u'\n') : QString());
        });
    }
}

const ExtensionInfo *StremioAddons::find(const QString &id) const
{
    const auto found = std::ranges::find(m_addons, id, &ExtensionInfo::id);
    return found == m_addons.cend() ? nullptr : &*found;
}

QString StremioAddons::baseOf(const ExtensionInfo &addon)
{
    QString base = addon.code.toString(QUrl::FullyEncoded | QUrl::RemoveQuery | QUrl::RemoveFragment);
    if (base.endsWith(kManifestEnding))
        base.chop(kManifestEnding.size());
    while (base.endsWith(u'/'))
        base.chop(1);
    return base;
}

QUrl StremioAddons::resourceAddress(const ExtensionInfo &addon, const QString &resource, const QString &type, const QString &id,
                                    const QStringList &extra)
{
    QString path = baseOf(addon) + u'/' + resource + u'/' + encoded(type) + u'/' + encoded(id);
    if (!extra.isEmpty())
        path += u'/' + extra.join(u'&');
    return QUrl::fromEncoded((path + QStringLiteral(".json")).toLatin1(), QUrl::StrictMode);
}

void StremioAddons::fetchJson(const QUrl &address, std::function<void(const QJsonObject &, const QString &)> done)
{
    download(address, [done = std::move(done)](const QByteArray &data, const QString &error) {
        if (!error.isEmpty())
            return done({}, error);
        QJsonParseError problem;
        const QJsonDocument document = QJsonDocument::fromJson(data, &problem);
        if (!document.isObject())
            return done({}, tr("The addon answered with something other than JSON."));
        done(document.object(), {});
    });
}

void StremioAddons::download(const QUrl &address, Downloaded done)
{
    if (!isSafe(address))
        return QTimer::singleShot(0, this, [done = std::move(done)] { done({}, tr("The address has to start with https://")); });
    if (m_fetch) {
        // Ends quietly if the host is gone by then.
        return m_fetch(address, [alive = m_alive, done = std::move(done)](const QByteArray &data, const QString &error) {
            if (*alive)
                done(data, error);
        });
    }
    QNetworkRequest request(address);
    request.setTransferTimeout(20s);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("TempestPlayer/%1").arg(QCoreApplication::applicationVersion()));
    QNetworkReply *reply = m_network->get(request);
    connect(reply, &QNetworkReply::downloadProgress, this, [reply](qint64 received) {
        if (received > kLargestAnswer)
            reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [reply, done = std::move(done)] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            qCInfo(lcStremio) << "Failed:" << reply->url().host() << reply->errorString(); // The path may hold keys.
            return done({}, tr("The addon did not answer: %1").arg(reply->errorString()));
        }
        done(reply->readAll(), {});
    });
}

void StremioAddons::answerLater(CallDone done, const QJsonValue &result, const QString &error)
{
    QTimer::singleShot(0, this, [done = std::move(done), result, error] { done(result, error); });
}

void StremioAddons::load()
{
    if (m_file.isEmpty())
        return;
    QFile file(m_file);
    if (!file.open(QIODevice::ReadOnly))
        return;
    for (const QJsonValue &entry : QJsonDocument::fromJson(file.readAll()).array()) {
        const QUrl address(entry[u"transportUrl"].toString());
        const QByteArray manifest = QJsonDocument(entry[u"manifest"].toObject()).toJson(QJsonDocument::Compact);
        if (const std::optional<ExtensionInfo> addon = readManifest(manifest, address); addon && isSafe(address))
            m_addons.append(*addon);
        else
            qCWarning(lcStremio) << "Skipping a damaged addon from" << address.host();
    }
}

void StremioAddons::save() const
{
    if (m_file.isEmpty())
        return;
    QJsonArray list;
    for (const ExtensionInfo &addon : m_addons)
        list.append(QJsonObject{{QStringLiteral("transportUrl"), addon.code.toString()}, {QStringLiteral("manifest"), addon.entry}});
    QDir().mkpath(QFileInfo(m_file).absolutePath());
    QSaveFile file(m_file);
    const QByteArray data = QJsonDocument(list).toJson();
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit())
        qCWarning(lcStremio) << "Could not save the addons";
}

} // namespace tempest
