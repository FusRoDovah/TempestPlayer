#include "LibraryController.h"

#include "Services/LibraryScanner.h"

#include <QDir>
#include <QScopeGuard>

#include <algorithm>
#include <chrono>

using namespace std::chrono_literals;

namespace tempest {

LibraryController::LibraryController(Services services, QObject *parent)
    : QObject(parent), m_services(std::move(services))
{
    m_writer.setMaxThreadCount(1);
    m_reader.setMaxThreadCount(1);

    m_searchDelay.setSingleShot(true);
    m_searchDelay.setInterval(120ms);
    connect(&m_searchDelay, &QTimer::timeout, this, &LibraryController::reload);

    // Copying an album reports many changes; look once things have settled.
    m_changeDelay.setSingleShot(true);
    m_changeDelay.setInterval(5s);
    connect(&m_changeDelay, &QTimer::timeout, this, &LibraryController::rescan);
    connect(&m_services.watcher, &IFolderWatcher::changed, this, [this] {
        if (!m_changeDelay.isActive())
            m_changeDelay.start();
    });
    m_regularScan.setInterval(15min);
    connect(&m_regularScan, &QTimer::timeout, this, &LibraryController::rescan);
    m_regularScan.start();

    // The writer goes first because it may have to create the database.
    changeFolders([](ILibraryStore &) {});
}

LibraryController::~LibraryController()
{
    m_stopScan.request_stop();
    m_writer.waitForDone();
    m_reader.waitForDone();
}

QVariantMap LibraryController::selection() const
{
    const auto group = std::ranges::find(m_groups.items(), m_selectedId, &GroupItem::id);
    if (group == m_groups.items().cend())
        return {};
    QString quality;
    if (!m_tracks.items().isEmpty()) {
        const TrackItem &first = m_tracks.items().constFirst();
        const bool sameFormat = std::ranges::all_of(m_tracks.items(), [&](const TrackItem &track) {
            return qualityText(track) == qualityText(first);
        });
        quality = sameFormat ? qualityText(first) : tr("Several formats");
    }
    return {
        {QStringLiteral("id"), group->id},
        {QStringLiteral("title"), group->title},
        {QStringLiteral("subtitle"), group->subtitle},
        {QStringLiteral("variousArtists"), group->variousArtists},
        {QStringLiteral("artworkKey"), group->artworkKey},
        {QStringLiteral("year"), group->year},
        {QStringLiteral("trackCount"), group->trackCount},
        {QStringLiteral("durationMs"), group->durationMs},
        {QStringLiteral("quality"), quality},
    };
}

QVariantList LibraryController::folders() const
{
    QVariantList result;
    for (const LibraryFolder &folder : m_folders) {
        result.append(QVariantMap{
            {QStringLiteral("id"), folder.id},
            {QStringLiteral("path"), QDir::toNativeSeparators(folder.path)},
            {QStringLiteral("available"), !m_unavailableFolders.contains(folder.path)},
        });
    }
    return result;
}

void LibraryController::setView(View view)
{
    if (view == m_view)
        return;
    m_view = view;
    m_selectedId.clear();
    m_groups.setItems({});
    m_tracks.setItems({});
    emit viewChanged();
    emit selectionChanged();
    reload();
}

void LibraryController::setSearchText(const QString &text)
{
    if (text == m_filter.text)
        return;
    m_filter.text = text;
    emit filterChanged();
    m_searchDelay.start();
}

void LibraryController::setFormat(const QString &format)
{
    if (format == m_filter.codec)
        return;
    m_filter.codec = format;
    emit filterChanged();
    reload();
}

void LibraryController::select(const QString &groupId)
{
    if (groupId == m_selectedId)
        return;
    m_selectedId = groupId;
    reloadTracks();
}

void LibraryController::play(int row)
{
    if (row >= 0 && row < m_tracks.items().size())
        emit playRequested(m_tracks.items(), row);
}

void LibraryController::addFolder(const QUrl &folder)
{
    const QString path = folder.toLocalFile();
    if (path.isEmpty())
        return;
    changeFolders([path](ILibraryStore &store) { store.transaction([&] { store.addFolder(path); }); });
}

void LibraryController::removeFolder(const QString &folderId)
{
    changeFolders([folderId](ILibraryStore &store) { store.transaction([&] { store.removeFolder(folderId); }); });
}

void LibraryController::rescan()
{
    if (m_scanning)
        m_scanAgain = true;
    else
        startScan();
}

QUrl LibraryController::artworkUrl(const QString &key) const
{
    return key.isEmpty() ? QUrl() : m_services.artworkUrl(key);
}

void LibraryController::runWrite(StoreTask task)
{
    run(m_writer, m_writeStore, std::move(task));
}

void LibraryController::runQuery(StoreTask task)
{
    run(m_reader, m_queryStore, std::move(task));
}

void LibraryController::run(QThreadPool &pool, std::unique_ptr<ILibraryStore> &store, StoreTask task)
{
    pool.start([this, &store, task = std::move(task)] {
        try {
            if (!store)
                store = m_services.openStore();
            task(*store);
        } catch (const std::exception &error) {
            post([this, reason = QString::fromUtf8(error.what())] { fail(reason); });
        }
    });
}

void LibraryController::post(std::function<void()> function)
{
    QMetaObject::invokeMethod(this, std::move(function), Qt::QueuedConnection);
}

std::optional<GroupKind> LibraryController::groupKind() const
{
    switch (m_view) {
    case Artists: return GroupKind::Artist;
    case Albums: return GroupKind::Album;
    case Genres: return GroupKind::Genre;
    case Tracks: break;
    }
    return std::nullopt;
}

void LibraryController::reload()
{
    m_searchDelay.stop();
    if (groupKind())
        reloadGroups();
    else
        reloadTracks();
}

void LibraryController::reloadGroups()
{
    const int request = ++m_groupsRequest;
    runQuery([this, request, kind = *groupKind(), filter = m_filter](ILibraryStore &store) {
        if (request != m_groupsRequest)
            return;
        post([this, request, groups = store.groups(kind, filter)] {
            if (request != m_groupsRequest || !groupKind())
                return;
            m_groups.setItems(groups);
            if (std::ranges::find(groups, m_selectedId, &GroupItem::id) == groups.cend())
                m_selectedId = groups.isEmpty() ? QString() : groups.constFirst().id;
            reloadTracks();
        });
    });
}

void LibraryController::reloadTracks()
{
    const int request = ++m_tracksRequest;
    const std::optional<GroupKind> kind = groupKind();
    std::optional<GroupRef> group;
    LibraryFilter filter = m_filter;
    if (kind) {
        group = GroupRef{*kind, m_selectedId};
        filter = {}; // The search chose the group; show all of it.
    }
    runQuery([this, request, filter, group](ILibraryStore &store) {
        if (request != m_tracksRequest)
            return;
        post([this, request, tracks = store.tracks(filter, group)] {
            if (request != m_tracksRequest)
                return;
            m_tracks.setItems(tracks);
            emit selectionChanged();
            if (!m_ready) {
                m_ready = true;
                emit readyChanged();
            }
        });
    });
}

void LibraryController::changeFolders(StoreTask change)
{
    // A long scan would delay the change; it continues with the next scan.
    m_stopScan.request_stop();
    runWrite([this, change = std::move(change)](ILibraryStore &store) {
        change(store);
        post([this, folders = store.folders()] {
            setFolders(folders);
            reload();
            rescan();
        });
    });
}

void LibraryController::setFolders(const QList<LibraryFolder> &folders)
{
    m_folders = folders;
    QStringList paths;
    for (const LibraryFolder &folder : folders)
        paths.append(folder.path);
    m_services.watcher.watch(paths);
    emit foldersChanged();
}

void LibraryController::startScan()
{
    m_scanning = true;
    m_scanAgain = false;
    m_scanDone = 0;
    m_scanTotal = 0;
    m_stopScan = std::stop_source();
    emit scanChanged();

    runWrite([this, stop = m_stopScan.get_token()](ILibraryStore &store) {
        // Whatever happens, the scan must not appear to run forever.
        ScanResult result;
        const auto finish = qScopeGuard([&] { post([this, result] { finishScan(result); }); });

        QElapsedTimer sinceProgress;
        QElapsedTimer sinceReload;
        sinceProgress.start();
        sinceReload.start();
        result = LibraryScanner(store, m_services.files).scan(stop, [&](int done, int total) {
            if (sinceProgress.durationElapsed() < 100ms)
                return;
            sinceProgress.restart();
            const bool reloadNow = sinceReload.durationElapsed() > 3s;
            if (reloadNow)
                sinceReload.restart();
            post([this, done, total, reloadNow] {
                m_scanDone = done;
                m_scanTotal = total;
                emit scanChanged();
                if (reloadNow)
                    reload();
            });
        });
        post([this, formats = store.formats()] {
            m_formats.clear();
            m_trackTotal = 0;
            for (const FormatCount &format : formats) {
                m_formats.append(QVariantMap{{QStringLiteral("codec"), format.codec},
                                             {QStringLiteral("trackCount"), format.trackCount}});
                m_trackTotal += format.trackCount;
            }
            emit formatsChanged();
        });
    });
}

void LibraryController::finishScan(const ScanResult &result)
{
    m_scanning = false;
    if (!result.cancelled) {
        qInfo("Library scan: %d added, %d updated, %d removed, %lld unreadable", result.added, result.updated,
              result.removed, qint64(result.unreadableFiles.size()));
        m_unreadableFiles = static_cast<int>(result.unreadableFiles.size());
        if (m_unavailableFolders != result.unavailableFolders) {
            m_unavailableFolders = result.unavailableFolders;
            emit foldersChanged();
        }
    }
    emit scanChanged();
    if (result.changedLibrary())
        reload();
    if (m_scanAgain)
        startScan();
}

void LibraryController::fail(const QString &reason)
{
    qWarning("Music library error: %ls", qUtf16Printable(reason));
    m_errorText = tr("The music library has a problem: %1").arg(reason);
    emit errorTextChanged();
}

} // namespace tempest
