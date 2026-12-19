#include "Services/FolderPlaylists.h"

#include "Library/ILibraryStore.h"

#include <QCollator>
#include <QFile>
#include <QSet>

#include <algorithm>

namespace tempest {

QList<TrackItem> trackFiles(ILibraryStore &library)
{
    QHash<QString, TrackItem> tracks;
    for (const TrackItem &track : library.tracks({}))
        tracks.insert(track.id, track);
    QList<TrackItem> files;
    QSet<QString> seen; // Library folders may contain each other.
    for (const LibraryFolder &folder : library.folders()) {
        for (const KnownFile &file : library.filesBelow(folder.path)) {
            const auto track = tracks.constFind(file.entityId);
            if (file.missing || track == tracks.cend() || seen.contains(file.stamp.path))
                continue;
            seen.insert(file.stamp.path);
            files.append(*track);
            files.last().path = file.stamp.path;
        }
    }
    return files;
}

QList<FolderPlaylist> findFolderPlaylists(const QList<TrackItem> &tracks,
                                          const std::function<bool(const QString &folder)> &isMarked)
{
    QHash<QString, QList<TrackItem>> byFolder;
    QStringList folders;
    for (const TrackItem &track : tracks) {
        const QString folder = track.path.section(u'/', 0, -2);
        if (folder.isEmpty())
            continue;
        if (!byFolder.contains(folder))
            folders.append(folder);
        byFolder[folder].append(track);
    }
    QCollator collator;
    collator.setNumericMode(true);
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    const auto name = [](const QString &folder) { return folder.section(u'/', -1); };
    std::ranges::sort(folders, [&](const QString &a, const QString &b) { return collator.compare(name(a), name(b)) < 0; });

    QList<FolderPlaylist> found;
    for (const QString &folder : std::as_const(folders)) {
        QList<TrackItem> songs = byFolder.value(folder);
        QSet<QString> albums;
        for (const TrackItem &track : std::as_const(songs))
            albums.insert(track.album.toCaseFolded());
        if (albums.size() < 2 || !isMarked(folder))
            continue;
        std::ranges::stable_sort(songs, [&](const TrackItem &a, const TrackItem &b) {
            return collator.compare(a.path.section(u'/', -1), b.path.section(u'/', -1)) < 0;
        });
        FolderPlaylist entry{.playlist = {.id = kFolderPlaylistPrefix + folder, .name = name(folder), .codec = {},
                                          .trackCount = int(songs.size()), .durationMs = 0},
                             .tracks = songs};
        QSet<QString> codecs;
        for (const TrackItem &track : std::as_const(songs)) {
            entry.playlist.durationMs += track.durationMs;
            codecs.insert(track.codec);
        }
        if (codecs.size() == 1)
            entry.playlist.codec = *codecs.cbegin();
        found.append(entry);
    }
    return found;
}

bool isTempestDlFolder(const QString &folder)
{
    QFile ini(folder + QStringLiteral("/desktop.ini"));
    if (!ini.open(QIODevice::ReadOnly))
        return false;
    return ini.read(4096).contains("folder-cover-");
}

} // namespace tempest
