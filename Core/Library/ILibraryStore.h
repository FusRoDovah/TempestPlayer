#pragma once

#include "Library/LibraryTypes.h"

#include <functional>

namespace tempest {

/// Persistent music library. An instance belongs to one thread; open one per
/// thread. Failures are reported as exceptions derived from std::exception.
class ILibraryStore {
public:
    virtual ~ILibraryStore() = default;

    /// Runs several changes as one unit: all are kept, or none if it throws.
    virtual void transaction(const std::function<void()> &changes) = 0;

    virtual QList<LibraryFolder> folders() = 0;
    virtual LibraryFolder addFolder(const QString &path) = 0;
    /// Hides the folder's tracks. They return, with their history and playlist
    /// entries, if the folder is added again.
    virtual void removeFolder(const QString &folderId) = 0;

    /// Every known file below the folder, including missing ones.
    virtual QList<KnownFile> filesBelow(const QString &folderPath) = 0;
    /// Files with the same size and content, wherever they were last seen.
    virtual QList<KnownFile> filesWithContent(qint64 sizeBytes, const QByteArray &hash) = 0;
    /// Missing files whose tags and duration match, for files that were moved
    /// and changed at the same time.
    virtual QList<KnownFile> missingFilesLike(const TrackMetadata &metadata) = 0;

    /// Creates or updates a track. Keeps the identity of `existing` if given.
    virtual void saveTrack(const FileStamp &stamp, const QByteArray &hash, const TrackMetadata &metadata,
                           const QString &artworkKey, const std::optional<KnownFile> &existing) = 0;
    /// The same for a video.
    virtual void saveVideo(const FileStamp &stamp, const QByteArray &hash, const QString &title,
                           const VideoMetadata &metadata, const QString &artworkKey,
                           const std::optional<KnownFile> &existing) = 0;
    /// Adds another copy of a track that is already in the library.
    virtual void addCopy(const FileStamp &stamp, const QByteArray &hash, const KnownFile &original) = 0;
    virtual void setMissing(const QString &fileId, bool missing) = 0;

    virtual QList<GroupItem> groups(GroupKind kind, const LibraryFilter &filter) = 0;
    /// All tracks, or those of one album, artist or genre.
    virtual QList<TrackItem> tracks(const LibraryFilter &filter, const std::optional<GroupRef> &group = {}) = 0;
    /// Upper and lower case do not matter. For several names as shown with a
    /// song, such as "A, B", this is the first of them.
    virtual std::optional<ArtistRef> findArtist(const QString &name) = 0;
    virtual QList<FormatCount> formats() = 0;
    /// Every video that has a file, in no particular order.
    virtual QList<VideoItem> videos() = 0;
};

} // namespace tempest
