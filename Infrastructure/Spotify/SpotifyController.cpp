#include "SpotifyController.h"

#include "SpotifyApi.h"
#include "SpotifyAuth.h"
#include "SpotifyEngine.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>

namespace tempest {
namespace {

constexpr int kMostSongs = 2000;
constexpr int kMostLists = 500;

// The picture nearest to 300 pixels: big enough for a card, not a poster.
QString pictureFrom(const QJsonValue &images)
{
    QString best;
    int bestDistance = INT_MAX;
    for (const QJsonValue &value : images.toArray()) {
        const QJsonObject image = value.toObject();
        const int width = image.value(u"width").toInt(300);
        const int distance = qAbs(width - 300);
        if (distance < bestDistance) {
            bestDistance = distance;
            best = image.value(u"url").toString();
        }
    }
    return best.startsWith(u"https://") ? best : QString();
}

QString namesOf(const QJsonValue &artists)
{
    QStringList names;
    for (const QJsonValue &artist : artists.toArray())
        names.append(artist.toObject().value(u"name").toString());
    return names.join(QStringLiteral(", "));
}

QString linkOf(const QJsonObject &object)
{
    const QString link = object.value(u"external_urls").toObject().value(u"spotify").toString();
    return link.startsWith(u"https://open.spotify.com/") ? link : QString();
}

} // namespace

QVariant SpotifyItemModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};
    const SpotifyItem &item = m_items.at(index.row());
    switch (role) {
    case KindRole: return int(item.kind);
    case TitleRole: return item.title;
    case SubtitleRole: return item.subtitle;
    case ArtworkRole: return item.artworkUrl.isEmpty() ? QUrl() : QUrl(item.artworkUrl);
    case DurationRole: return item.durationMs;
    case UriRole: return item.uri;
    case WhenRole: return item.when;
    }
    return {};
}

QHash<int, QByteArray> SpotifyItemModel::roleNames() const
{
    return {{KindRole, "kind"},         {TitleRole, "title"}, {SubtitleRole, "subtitle"}, {ArtworkRole, "artwork"},
            {DurationRole, "durationMs"}, {UriRole, "uri"},   {WhenRole, "when"}};
}

void SpotifyItemModel::setItems(QList<SpotifyItem> items)
{
    beginResetModel();
    m_items = std::move(items);
    endResetModel();
    emit countChanged();
}

SpotifyController::SpotifyController(SpotifyAuth &auth, SpotifyApi &api, SpotifyEngine &engine, QObject *parent)
    : QObject(parent), m_auth(auth), m_api(api), m_engine(engine)
{
    connect(&auth, &SpotifyAuth::sessionChanged, this, [this] {
        m_cache.clear();
        m_stack.clear();
        emit viewChanged();
        emit sessionChanged();
        if (signedIn()) {
            setProblem({});
            reload();
        } else {
            m_userName.clear();
            emit userChanged();
            m_items.setItems({});
            m_devices.clear();
            emit devicesChanged();
        }
    });
    connect(&auth, &SpotifyAuth::signingInChanged, this, &SpotifyController::signingInChanged);
    connect(&auth, &SpotifyAuth::problem, this, &SpotifyController::setProblem);
    connect(&api, &SpotifyApi::failed, this, [this](const SpotifyApi::Answer &answer) {
        if (answer.reason == u"QUOTA_EXCEEDED")
            setProblem(tr("This Spotify app has used up its requests for now. Try again later."));
        else if (answer.status == 403 && answer.reason != u"PREMIUM_REQUIRED")
            setProblem(tr("Spotify does not let this app see that."));
        else if (answer.status == 429)
            setProblem(tr("Spotify asks to slow down. Try again in a minute."));
        else if (answer.status >= 500)
            setProblem(tr("Spotify is having trouble. Try again later."));
    });
    if (signedIn())
        reload();
}

QString SpotifyController::clientId() const
{
    return m_auth.clientId();
}

void SpotifyController::setClientId(const QString &clientId)
{
    if (clientId.trimmed() == m_auth.clientId())
        return;
    m_auth.setClientId(clientId);
    emit clientIdChanged();
}

bool SpotifyController::signedIn() const
{
    return m_auth.hasSession();
}

bool SpotifyController::signingIn() const
{
    return m_auth.isSigningIn();
}

void SpotifyController::signIn()
{
    setProblem({});
    m_auth.signIn();
}

void SpotifyController::cancelSignIn()
{
    m_auth.cancelSignIn();
}

void SpotifyController::signOut()
{
    m_engine.stop();
    m_auth.signOut();
}

void SpotifyController::setSection(Section section)
{
    if (section == m_section && m_stack.isEmpty())
        return;
    m_section = section;
    m_stack.clear();
    emit sectionChanged();
    emit viewChanged();
    loadSection();
}

void SpotifyController::setRange(Range range)
{
    if (range == m_range)
        return;
    m_range = range;
    emit rangeChanged();
    if ((m_section == TopTracks || m_section == TopArtists) && m_stack.isEmpty())
        loadSection();
    if (m_topsWanted)
        loadTops();
}

void SpotifyController::setDeviceId(const QString &deviceId)
{
    if (deviceId == m_deviceId)
        return;
    m_deviceId = deviceId;
    m_engine.setDevice(deviceId);
    emit devicesChanged();
}

void SpotifyController::reload()
{
    m_cache.clear();
    m_stack.clear();
    emit viewChanged();
    if (!signedIn())
        return;
    loadUser();
    refreshDevices();
    loadSection();
}

void SpotifyController::loadUser()
{
    m_api.get(QStringLiteral("me"), [this](const SpotifyApi::Answer &answer) {
        if (!answer.ok())
            return;
        const QJsonObject me = answer.json.object();
        m_userName = me.value(u"display_name").toString(me.value(u"id").toString());
        emit userChanged();
    });
}

void SpotifyController::refreshDevices()
{
    m_api.get(QStringLiteral("me/player/devices"), [this](const SpotifyApi::Answer &answer) {
        if (!answer.ok())
            return;
        m_devices.clear();
        bool known = m_deviceId.isEmpty();
        for (const QJsonValue &value : answer.json.object().value(u"devices").toArray()) {
            const QJsonObject device = value.toObject();
            if (device.value(u"is_restricted").toBool() || device.value(u"id").toString().isEmpty())
                continue;
            known = known || device.value(u"id").toString() == m_deviceId;
            m_devices.append(QVariantMap{{QStringLiteral("id"), device.value(u"id").toString()},
                                         {QStringLiteral("name"), device.value(u"name").toString()},
                                         {QStringLiteral("type"), device.value(u"type").toString()},
                                         {QStringLiteral("active"), device.value(u"is_active").toBool()}});
        }
        if (!known) { // That device went away.
            m_deviceId.clear();
            m_engine.setDevice({});
        }
        emit devicesChanged();
    });
}

QString SpotifyController::sectionKey(Section section) const
{
    const bool ranked = section == TopTracks || section == TopArtists;
    return QString::number(int(section)) + (ranked ? u'/' + QString::number(int(m_range)) : QString());
}

void SpotifyController::loadSection()
{
    if (!signedIn())
        return;
    const int generation = ++m_generation;
    if (!m_cache.contains(sectionKey(m_section)))
        m_items.setItems({});
    load(m_section, [this, generation](const QList<SpotifyItem> &items) {
        if (generation == m_generation)
            show(items);
    });
}

void SpotifyController::load(Section section, std::function<void(const QList<SpotifyItem> &)> done)
{
    const QString key = sectionKey(section);
    if (m_cache.contains(key))
        return done(m_cache.value(key));
    const auto keep = [this, key, done = std::move(done)](const QList<SpotifyItem> &items) {
        m_cache.insert(key, items);
        done(items);
    };
    static const char *ranges[] = {"short_term", "medium_term", "long_term"};
    const QString range = QString::fromLatin1(ranges[int(m_range)]);
    switch (section) {
    case Liked:
        return fetch(QStringLiteral("me/tracks?limit=50"), {}, kMostSongs, [keep](const QJsonArray &rows) {
            QList<SpotifyItem> items;
            for (const QJsonValue &row : rows)
                if (auto track = trackFrom(row.toObject().value(u"track").toObject()))
                    items.append(*track);
            keep(items);
        });
    case Albums:
        return fetch(QStringLiteral("me/albums?limit=50"), {}, kMostLists, [keep](const QJsonArray &rows) {
            QList<SpotifyItem> items;
            for (const QJsonValue &row : rows)
                if (auto album = itemFrom(SpotifyItem::Album, row.toObject().value(u"album").toObject()))
                    items.append(*album);
            keep(items);
        });
    case Playlists:
        return fetch(QStringLiteral("me/playlists?limit=50"), {}, kMostLists, [keep](const QJsonArray &rows) {
            QList<SpotifyItem> items;
            for (const QJsonValue &row : rows)
                if (auto playlist = itemFrom(SpotifyItem::Playlist, row.toObject()))
                    items.append(*playlist);
            keep(items);
        });
    case Artists:
        return fetch(QStringLiteral("me/following?type=artist&limit=50"), QStringLiteral("artists"), kMostLists,
                     [keep](const QJsonArray &rows) {
            QList<SpotifyItem> items;
            for (const QJsonValue &row : rows)
                if (auto artist = itemFrom(SpotifyItem::Artist, row.toObject()))
                    items.append(*artist);
            keep(items);
        });
    case Recent:
        // Spotify keeps the last 50.
        return fetch(QStringLiteral("me/player/recently-played?limit=50"), {}, 50, [keep](const QJsonArray &rows) {
            QList<SpotifyItem> items;
            for (const QJsonValue &row : rows) {
                if (auto track = trackFrom(row.toObject().value(u"track").toObject())) {
                    const QDateTime when = QDateTime::fromString(row.toObject().value(u"played_at").toString(), Qt::ISODateWithMs);
                    track->when = when.isValid() ? QLocale().toString(when.toLocalTime(), QLocale::ShortFormat) : QString();
                    items.append(*track);
                }
            }
            keep(items);
        });
    case TopTracks:
        return fetch(QStringLiteral("me/top/tracks?limit=50&time_range=") + range, {}, 50, [keep](const QJsonArray &rows) {
            QList<SpotifyItem> items;
            for (const QJsonValue &row : rows)
                if (auto track = trackFrom(row.toObject()))
                    items.append(*track);
            keep(items);
        });
    case TopArtists:
        return fetch(QStringLiteral("me/top/artists?limit=50&time_range=") + range, {}, 50, [keep](const QJsonArray &rows) {
            QList<SpotifyItem> items;
            for (const QJsonValue &row : rows)
                if (auto artist = itemFrom(SpotifyItem::Artist, row.toObject()))
                    items.append(*artist);
            keep(items);
        });
    }
}

void SpotifyController::fetch(const QString &path, const QString &listKey, int limit,
                              std::function<void(const QJsonArray &)> done)
{
    ++m_loading;
    emit loadingChanged();
    m_api.getAll(path, listKey, limit, [this, done = std::move(done)](const QJsonArray &rows) {
        --m_loading;
        emit loadingChanged();
        done(rows);
    });
}

void SpotifyController::show(const QList<SpotifyItem> &items)
{
    m_items.setItems(items);
}

void SpotifyController::activate(int row)
{
    if (row < 0 || row >= m_items.rowCount())
        return;
    const SpotifyItem item = m_items.items().at(row);
    switch (item.kind) {
    case SpotifyItem::Track:
        return playItems(m_items.items(), row);
    case SpotifyItem::Album:
        return openView(item.title, item.link, QStringLiteral("albums/%1/tracks?limit=50").arg(item.id), {}, {},
                        item.artworkUrl);
    case SpotifyItem::Playlist:
        return openView(item.title, item.link, QStringLiteral("playlists/%1/items?limit=50").arg(item.id), {},
                        QStringLiteral("item"), {});
    case SpotifyItem::Artist:
        return openView(item.title, item.link,
                        QStringLiteral("artists/%1/albums?include_groups=album,single&limit=50").arg(item.id), {}, {},
                        {}, SpotifyItem::Album);
    }
}

void SpotifyController::playItems(const QList<SpotifyItem> &items, int row)
{
    QList<TrackItem> tracks;
    int index = 0;
    for (int i = 0; i < items.size(); ++i) {
        const SpotifyItem &item = items.at(i);
        if (item.kind != SpotifyItem::Track)
            continue;
        if (i == row)
            index = int(tracks.size());
        tracks.append({.id = {},
                       .title = item.title,
                       .artist = item.artist,
                       .album = item.album,
                       .path = item.uri,
                       .codec = QStringLiteral("Spotify"),
                       .artworkKey = item.artworkUrl,
                       .durationMs = item.durationMs});
    }
    emit playRequested(tracks, index);
}

void SpotifyController::loadTops()
{
    m_topsWanted = true;
    emit topsChanged();
    if (!signedIn())
        return;
    for (const Section section : {TopTracks, TopArtists})
        load(section, [this](const QList<SpotifyItem> &) { emit topsChanged(); });
}

QVariantList SpotifyController::listOf(Section section) const
{
    QVariantList list;
    const QList<SpotifyItem> items = m_cache.value(sectionKey(section));
    for (const SpotifyItem &item : items) {
        list.append(QVariantMap{{QStringLiteral("title"), item.title},
                                {QStringLiteral("subtitle"), item.kind == SpotifyItem::Track ? item.subtitle : QString()},
                                {QStringLiteral("artwork"), QUrl(item.artworkUrl)},
                                {QStringLiteral("value"), QString()}});
    }
    return list;
}

void SpotifyController::playTop(int row)
{
    const QList<SpotifyItem> songs = m_cache.value(sectionKey(TopTracks));
    if (row >= 0 && row < songs.size())
        playItems(songs, row);
}

void SpotifyController::openTopArtist(int row)
{
    if (!m_cache.contains(sectionKey(TopArtists)))
        return;
    setSection(TopArtists); // Known already, so it is shown at once.
    activate(row);
    emit artistOpened();
}

void SpotifyController::openView(const QString &heading, const QString &link, const QString &path,
                                 const QString &listKey, const QString &wrapper, const QString &artworkFallback,
                                 SpotifyItem::Kind kind)
{
    if (!m_stack.isEmpty())
        m_stack.last().items = m_items.items();
    else
        m_cache.insert(sectionKey(m_section), m_items.items());
    m_stack.append({heading, link, {}});
    emit viewChanged();
    m_items.setItems({});
    const int generation = ++m_generation;
    const int depth = int(m_stack.size());
    fetch(path, listKey, kMostSongs, [=, this](const QJsonArray &rows) {
        QList<SpotifyItem> items;
        for (const QJsonValue &row : rows) {
            QJsonObject object = row.toObject();
            if (kind != SpotifyItem::Track) {
                if (auto item = itemFrom(kind, object))
                    items.append(*item);
                continue;
            }
            // Playlists hold their songs in "item"; Spotify called it "track" before 2026.
            if (!wrapper.isEmpty())
                object = object.value(wrapper).isObject() ? object.value(wrapper).toObject() : object.value(u"track").toObject();
            if (auto track = trackFrom(object, artworkFallback)) {
                if (track->album.isEmpty())
                    track->album = heading;
                items.append(*track);
            }
        }
        if (generation != m_generation || m_stack.size() != depth)
            return;
        m_stack.last().items = items;
        show(items);
    });
}

void SpotifyController::back()
{
    if (m_stack.isEmpty())
        return;
    m_stack.removeLast();
    ++m_generation;
    emit viewChanged();
    if (m_stack.isEmpty())
        loadSection();
    else
        show(m_stack.last().items);
}

void SpotifyController::openInSpotify(int row)
{
    if (row >= 0 && row < m_items.rowCount() && !m_items.items().at(row).link.isEmpty())
        emit linkRequested(QUrl(m_items.items().at(row).link));
}

void SpotifyController::openHeadingInSpotify()
{
    if (!headingLink().isEmpty())
        emit linkRequested(QUrl(headingLink()));
}

void SpotifyController::setProblem(const QString &text)
{
    if (text == m_problem)
        return;
    m_problem = text;
    emit problemChanged();
}

std::optional<SpotifyItem> SpotifyController::trackFrom(const QJsonObject &track, const QString &artworkFallback)
{
    // Podcast episodes and the user's own local files cannot be played here.
    if (track.value(u"type").toString(QStringLiteral("track")) != u"track" || track.value(u"is_local").toBool())
        return std::nullopt;
    const QString uri = track.value(u"uri").toString();
    if (!uri.startsWith(u"spotify:track:"))
        return std::nullopt;
    const QJsonObject album = track.value(u"album").toObject();
    SpotifyItem item{.kind = SpotifyItem::Track,
                     .id = track.value(u"id").toString(),
                     .uri = uri,
                     .title = track.value(u"name").toString(),
                     .subtitle = namesOf(track.value(u"artists")),
                     .album = album.value(u"name").toString(),
                     .artist = {},
                     .artworkUrl = pictureFrom(album.value(u"images")),
                     .link = linkOf(track),
                     .durationMs = track.value(u"duration_ms").toInteger(),
                     .when = {}};
    item.artist = item.subtitle;
    if (item.artworkUrl.isEmpty())
        item.artworkUrl = artworkFallback;
    return item;
}

std::optional<SpotifyItem> SpotifyController::itemFrom(SpotifyItem::Kind kind, const QJsonObject &object)
{
    const QString id = object.value(u"id").toString();
    if (id.isEmpty())
        return std::nullopt;
    SpotifyItem item{.kind = kind,
                     .id = id,
                     .uri = object.value(u"uri").toString(),
                     .title = object.value(u"name").toString(),
                     .subtitle = {},
                     .album = {},
                     .artist = {},
                     .artworkUrl = pictureFrom(object.value(u"images")),
                     .link = linkOf(object),
                     .durationMs = 0,
                     .when = {}};
    switch (kind) {
    case SpotifyItem::Album: {
        item.subtitle = namesOf(object.value(u"artists"));
        const QString year = object.value(u"release_date").toString().left(4);
        if (!year.isEmpty())
            item.subtitle += QStringLiteral(" · ") + year;
        break;
    }
    case SpotifyItem::Playlist: {
        // Spotify renamed "tracks" to "items" in 2026.
        const QJsonObject contents = object.value(u"items").isObject() ? object.value(u"items").toObject()
                                                                        : object.value(u"tracks").toObject();
        const QString owner = object.value(u"owner").toObject().value(u"display_name").toString();
        const int total = contents.value(u"total").toInt(-1);
        item.subtitle = total < 0 ? owner
                                  : (owner.isEmpty() ? QString() : owner + QStringLiteral(" · "))
                                        + (total == 1 ? tr("1 song") : tr("%1 songs").arg(total));
        break;
    }
    case SpotifyItem::Artist:
        item.subtitle = tr("Artist");
        break;
    case SpotifyItem::Track:
        break;
    }
    return item;
}

} // namespace tempest
