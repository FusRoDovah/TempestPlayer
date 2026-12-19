#pragma once

#include "Database.h"
#include "Library/ILibraryStore.h"

namespace tempest {

class SqliteLibraryStore final : public ILibraryStore {
public:
    /// The database must have the current schema and outlive the store.
    explicit SqliteLibraryStore(Database &database) : m_db(database) {}

    void transaction(const std::function<void()> &changes) override;

    QList<LibraryFolder> folders() override;
    LibraryFolder addFolder(const QString &path) override;
    void removeFolder(const QString &folderId) override;

    QList<KnownFile> filesBelow(const QString &folderPath) override;
    QList<KnownFile> filesWithContent(qint64 sizeBytes, const QByteArray &hash) override;
    QList<KnownFile> missingFilesLike(const TrackMetadata &metadata) override;

    void saveTrack(const FileStamp &stamp, const QByteArray &hash, const TrackMetadata &metadata,
                   const QString &artworkKey, const std::optional<KnownFile> &existing) override;
    void saveVideo(const FileStamp &stamp, const QByteArray &hash, const QString &title, const VideoMetadata &metadata,
                   const QString &artworkKey, const std::optional<KnownFile> &existing) override;
    void addCopy(const FileStamp &stamp, const QByteArray &hash, const KnownFile &original) override;
    void setMissing(const QString &fileId, bool missing) override;

    QList<GroupItem> groups(GroupKind kind, const LibraryFilter &filter) override;
    QList<TrackItem> tracks(const LibraryFilter &filter, const std::optional<GroupRef> &group = {}) override;
    std::optional<ArtistRef> findArtist(const QString &name) override;
    QList<FormatCount> formats() override;
    QList<VideoItem> videos() override;

private:
    QString createEntity(const QString &kind);
    /// The existing file's entity, marked as changed, or a new one.
    QString entityFor(const std::optional<KnownFile> &existing, const QString &kind);
    QString artistId(const QString &name);
    QString genreId(const QString &name);
    QString albumId(const TrackMetadata &metadata, const QString &path);
    QString folderIdFor(const QString &path);
    void saveFile(const QString &fileId, const QString &entityId, const FileStamp &stamp, const QByteArray &hash,
                  const TrackMetadata &metadata);
    void saveArtwork(const QString &entityId, const QString &artworkKey);
    void updateSearch(const QString &entityId, const TrackMetadata &metadata);

    Database &m_db;
};

} // namespace tempest
