#include "PlaylistController.h"

#include "Services/FolderPlaylists.h"
#include "Services/M3uFile.h"
#include "Services/StoreRunner.h"

#include <QFile>
#include <QFileInfo>
#include <QSaveFile>

namespace tempest {
namespace {

const QString kFavoritesId = QStringLiteral("favorites");

enum Role { IdRole = Qt::UserRole, NameRole, CodecRole, TrackCountRole, DurationRole };

} // namespace

QVariant PlaylistListModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};
    const PlaylistItem &playlist = m_items.at(index.row());
    switch (role) {
    case IdRole: return playlist.id;
    case NameRole: return playlist.name;
    case CodecRole: return playlist.codec;
    case TrackCountRole: return playlist.trackCount;
    case DurationRole: return playlist.durationMs;
    }
    return {};
}

QHash<int, QByteArray> PlaylistListModel::roleNames() const
{
    return {
        {IdRole, "playlistId"},
        {NameRole, "name"},
        {CodecRole, "codec"},
        {TrackCountRole, "trackCount"},
        {DurationRole, "durationMs"},
    };
}

PlaylistController::PlaylistController(StoreRunner &runner, QObject *parent) : QObject(parent), m_runner(runner)
{
    reload();
}

QString PlaylistController::openName() const
{
    if (m_openId == kFavoritesId)
        return tr("Favorites");
    if (openIsFolder()) {
        const auto folder = std::ranges::find(m_folderPlaylists.items(), m_openId, &PlaylistItem::id);
        return folder == m_folderPlaylists.items().cend() ? QString() : folder->name;
    }
    const auto playlist = std::ranges::find(m_playlists.items(), m_openId, &PlaylistItem::id);
    return playlist == m_playlists.items().cend() ? QString() : playlist->name;
}

void PlaylistController::reload()
{
    struct Content {
        QList<PlaylistItem> playlists;
        QList<TrackItem> favorites;
        QList<FolderPlaylist> folders;
    };
    m_runner.query(
        this,
        [](IStore &store) {
            return Content{store.user().playlists(), store.user().favorites(),
                           findFolderPlaylists(trackFiles(store.library()), &isTempestDlFolder)};
        },
        [this](const Content &content) {
            m_playlists.setItems(content.playlists);
            QList<PlaylistItem> folders;
            m_folderTracks.clear();
            for (const FolderPlaylist &folder : content.folders) {
                folders.append(folder.playlist);
                m_folderTracks.insert(folder.playlist.id, folder.tracks);
            }
            m_folderPlaylists.setItems(folders);
            if (openIsFolder())
                reloadOpen(); // The folder's songs may have changed.
            m_favorites.clear();
            for (const TrackItem &track : content.favorites)
                m_favorites.insert(track.id);
            ++m_favoritesRevision;
            emit favoritesChanged();
            if (!m_openId.isEmpty() && openName().isEmpty())
                m_openId.clear(); // It was deleted.
            emit openChanged();
        });
    reloadOpen();
}

void PlaylistController::reloadOpen()
{
    if (m_openId.isEmpty()) {
        m_entryIds.clear();
        m_tracks.setItems({});
        return;
    }
    if (openIsFolder()) {
        m_entryIds.clear();
        m_tracks.setItems(m_folderTracks.value(m_openId));
        return;
    }
    m_runner.query(
        this,
        [id = m_openId](IStore &store) {
            QList<PlaylistEntry> entries;
            if (id == kFavoritesId) {
                for (const TrackItem &track : store.user().favorites())
                    entries.append({.id = {}, .track = track});
            } else {
                entries = store.user().playlistEntries(id);
            }
            return std::pair(id, entries);
        },
        [this](const std::pair<QString, QList<PlaylistEntry>> &loaded) {
            if (loaded.first != m_openId)
                return;
            QList<TrackItem> tracks;
            m_entryIds.clear();
            for (const PlaylistEntry &entry : loaded.second) {
                tracks.append(entry.track);
                m_entryIds.append(entry.id);
            }
            m_tracks.setItems(tracks);
        });
}

void PlaylistController::change(std::function<void(IUserStore &)> change)
{
    m_runner.write(
        this,
        [change = std::move(change)](IStore &store) {
            change(store.user());
            return true;
        },
        [this](bool) { reload(); });
}

void PlaylistController::create(const QString &name, const QStringList &trackIds)
{
    const QString trimmed = name.trimmed();
    if (!trimmed.isEmpty())
        change([trimmed, trackIds](IUserStore &store) { store.createPlaylist(trimmed, trackIds); });
}

void PlaylistController::rename(const QString &playlistId, const QString &name)
{
    const QString trimmed = name.trimmed();
    if (!trimmed.isEmpty())
        change([playlistId, trimmed](IUserStore &store) { store.renamePlaylist(playlistId, trimmed); });
}

void PlaylistController::remove(const QString &playlistId)
{
    if (playlistId == m_openId)
        close();
    change([playlistId](IUserStore &store) { store.deletePlaylist(playlistId); });
}

void PlaylistController::move(int from, int to)
{
    if (from >= 0 && from < m_playlists.items().size())
        change([id = m_playlists.items().at(from).id, to](IUserStore &store) { store.movePlaylist(id, to); });
}

void PlaylistController::addTracks(const QString &playlistId, const QStringList &trackIds)
{
    const auto playlist = std::ranges::find(m_playlists.items(), playlistId, &PlaylistItem::id);
    if (playlist == m_playlists.items().cend() || trackIds.isEmpty())
        return;
    change([playlistId, trackIds](IUserStore &store) { store.addToPlaylist(playlistId, trackIds); });
    emit notice(trackIds.size() == 1 ? tr("Added to %1").arg(playlist->name)
                                     : tr("%1 tracks added to %2").arg(trackIds.size()).arg(playlist->name));
}

void PlaylistController::setFavorite(const QString &trackId, bool favorite)
{
    if (trackId.isEmpty() || favorite == isFavorite(trackId))
        return;
    // Show it at once; the reload confirms it.
    if (favorite)
        m_favorites.insert(trackId);
    else
        m_favorites.remove(trackId);
    ++m_favoritesRevision;
    emit favoritesChanged();
    change([trackId, favorite](IUserStore &store) { store.setFavorite(trackId, favorite); });
}

void PlaylistController::open(const QString &playlistId)
{
    if (playlistId == m_openId)
        return;
    m_openId = playlistId;
    m_entryIds.clear();
    m_tracks.setItems({});
    emit openChanged();
    reloadOpen();
}

void PlaylistController::play(int row)
{
    if (row >= -1 && row < m_tracks.items().size())
        emit playRequested(m_tracks.items(), row);
}

void PlaylistController::removeRow(int row)
{
    if (m_openId == kFavoritesId)
        setFavorite(trackId(row), false);
    else if (row >= 0 && row < m_entryIds.size())
        change([id = m_entryIds.at(row)](IUserStore &store) { store.removeFromPlaylist(id); });
}

void PlaylistController::moveRow(int from, int to)
{
    if (m_openId == kFavoritesId || from == to || from < 0 || to < 0 || from >= m_entryIds.size()
        || to >= m_entryIds.size())
        return;
    const QString before = m_entryIds.value(to > from ? to + 1 : to);
    change([id = m_entryIds.at(from), before](IUserStore &store) { store.movePlaylistEntry(id, before); });
}

QString PlaylistController::trackId(int row) const
{
    return m_tracks.items().value(row).id;
}

void PlaylistController::exportTo(const QUrl &file)
{
    const QString path = file.toLocalFile();
    QSaveFile output(path);
    const QByteArray content = writeM3u(m_tracks.items(), QFileInfo(path).absolutePath());
    if (output.open(QIODevice::WriteOnly) && output.write(content) == content.size() && output.commit())
        emit notice(tr("Playlist exported"));
    else
        emit notice(tr("The playlist could not be exported: %1").arg(output.errorString()));
}

void PlaylistController::importFrom(const QUrl &file)
{
    constexpr qint64 largestFile = 20 * 1024 * 1024;
    const QFileInfo info(file.toLocalFile());
    QFile input(info.filePath());
    if (!input.open(QIODevice::ReadOnly) || input.size() > largestFile) {
        emit notice(tr("The playlist could not be read."));
        return;
    }
    m_runner.write(
        this,
        [name = info.completeBaseName(), paths = parseM3u(input.readAll(), info.absolutePath())](IStore &store) {
            QStringList ids;
            for (const TrackItem &track : store.user().tracksByPath(paths)) {
                if (!track.id.isEmpty())
                    ids.append(track.id);
            }
            if (!ids.isEmpty())
                store.user().createPlaylist(name, ids);
            return std::pair(ids.size(), paths.size());
        },
        [this](const std::pair<qsizetype, qsizetype> &result) {
            const auto [found, listed] = result;
            if (found == 0)
                emit notice(tr("None of the files in this playlist are in your library."));
            else if (found < listed)
                emit notice(tr("Playlist imported. %1 of %2 files are not in your library.").arg(listed - found).arg(listed));
            else
                emit notice(tr("Playlist imported"));
            reload();
        });
}

void PlaylistController::enqueue(const QStringList &trackIds, bool next)
{
    m_runner.query(
        this,
        [trackIds](IStore &store) { return store.user().tracksById(trackIds); },
        [this, next](const QList<TrackItem> &tracks) {
            if (tracks.isEmpty())
                return;
            emit enqueueRequested(tracks, next);
            emit notice(tracks.size() == 1 ? tr("Added to the queue") : tr("%1 tracks added to the queue").arg(tracks.size()));
        });
}

} // namespace tempest
