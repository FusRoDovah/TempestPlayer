#pragma once

#include "Library/LibraryTypes.h"
#include "Library/UserTypes.h"

#include <QHash>

#include <functional>

namespace tempest {

class ILibraryStore;

/// A playlist that a downloader saved as a folder of its own.
struct FolderPlaylist {
    PlaylistItem playlist; ///< Its ID starts with kFolderPlaylistPrefix.
    QList<TrackItem> tracks;
};

inline const QString kFolderPlaylistPrefix = QStringLiteral("folder:");

/// One item for each music file that is there. A song that lies in several
/// folders is one track in the library, but belongs to each of them.
QList<TrackItem> trackFiles(ILibraryStore &library);

/// Finds playlists among the folders of the library. A folder counts when
/// isMarked says so, and its songs come from at least two albums: a folder
/// with one album is shown as that album already. Tracks keep their order.
QList<FolderPlaylist> findFolderPlaylists(const QList<TrackItem> &tracks,
                                          const std::function<bool(const QString &folder)> &isMarked);

/// TempestDL gives each playlist and album folder its picture as icon, with
/// a desktop.ini that names a "folder-cover-*.ico" file.
bool isTempestDlFolder(const QString &folder);

} // namespace tempest
