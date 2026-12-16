#pragma once

#include "Library/ILibraryStore.h"
#include "Library/IMediaFiles.h"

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

    LibraryScanner(ILibraryStore &store, IMediaFiles &files) : m_store(store), m_files(files) {}

    /// Keeps everything finished so far if cancelled.
    /// `betweenBatches` runs now and then while no transaction is open.
    ScanResult scan(std::stop_token stop, const Progress &progress = {},
                    const std::function<void()> &betweenBatches = {});

private:
    void compareFolder(const LibraryFolder &folder, std::stop_token stop, ScanResult &result);
    void importFile(const FileStamp &file, ScanResult &result);
    /// Finds the record this content belonged to before it was moved.
    std::optional<KnownFile> movedFrom(const FileStamp &file, const QList<KnownFile> &sameContent,
                                       const TrackMetadata &metadata);
    QString artworkFor(const FileStamp &file, const TrackMetadata &metadata);

    ILibraryStore &m_store;
    IMediaFiles &m_files;
    QList<FileStamp> m_toImport;
    QHash<QString, KnownFile> m_changed; ///< By path, as found on disk.
    QHash<QString, QString> m_folderArtwork;
};

} // namespace tempest
