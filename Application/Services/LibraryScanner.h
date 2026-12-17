#pragma once

#include "Library/ILibraryStore.h"
#include "Library/IMediaFiles.h"
#include "Library/IVideoFiles.h"

#include <QHash>

#include <stop_token>

namespace tempest {

struct ScanResult {
    int added = 0;
    int updated = 0; ///< Changed or moved files.
    int removed = 0;
    QStringList unreadableFiles;
    QStringList unavailableFolders; ///< For example on an unplugged drive.
    bool cancelled = false;

    bool changedLibrary() const { return added + updated + removed > 0; }
};

/// Brings the library in line with the files on disk. Runs on the calling
/// thread; only new and changed files are opened.
class LibraryScanner {
public:
    /// Called with the number of files done and the number to do.
    using Progress = std::function<void(int done, int total)>;

    /// Ignores videos if `videos` is null.
    LibraryScanner(ILibraryStore &store, IMediaFiles &files, IVideoFiles *videos = nullptr)
        : m_store(store), m_files(files), m_videos(videos)
    {
    }

    /// Keeps everything finished so far if cancelled.
    /// `betweenBatches` runs now and then while no transaction is open.
    ScanResult scan(std::stop_token stop, const Progress &progress = {},
                    const std::function<void()> &betweenBatches = {});

private:
    void compareFolder(const LibraryFolder &folder, std::stop_token stop, ScanResult &result);
    void importFile(const FileStamp &file, ScanResult &result);
    void importMusic(const FileStamp &file, const QByteArray &hash, const TrackMetadata &metadata, ScanResult &result);
    void importVideo(const FileStamp &file, const QByteArray &hash, const VideoMetadata &metadata, ScanResult &result);
    /// The record to keep for this file. If it is merely another copy of a
    /// known one, adds it as such and returns nothing.
    struct Origin { std::optional<KnownFile> existing; bool isCopy = false; };
    Origin originOf(const FileStamp &file, const QByteArray &hash, const TrackMetadata *music, ScanResult &result);
    /// Finds the record this content belonged to before it was moved.
    std::optional<KnownFile> movedFrom(const FileStamp &file, const QList<KnownFile> &sameContent,
                                       const TrackMetadata *music);
    QString artworkFor(const FileStamp &file, const TrackMetadata &metadata);

    ILibraryStore &m_store;
    IMediaFiles &m_files;
    IVideoFiles *m_videos;
    QList<FileStamp> m_toImport;
    QHash<QString, KnownFile> m_changed; ///< By path, as found on disk.
    QHash<QString, QString> m_folderArtwork;
};

} // namespace tempest
