#pragma once

#include "ArtworkCache.h"
#include "Library/IMediaFiles.h"

namespace tempest {

class MediaFiles final : public IMediaFiles {
public:
    explicit MediaFiles(ArtworkCache artwork) : m_artwork(std::move(artwork)) {}

    std::optional<TrackMetadata> readMetadata(const QString &path) override;
    QByteArray contentHash(const QString &path) override;
    QString cacheArtwork(const QByteArray &data) override;
    QByteArray folderArtwork(const QString &folderPath) override;

private:
    ArtworkCache m_artwork;
};

} // namespace tempest
