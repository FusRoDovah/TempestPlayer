#pragma once

#include "Library/LibraryTypes.h"

namespace tempest {

/// Reads music files for the library. Used from a background thread.
class IMediaFiles {
public:
    virtual ~IMediaFiles() = default;

    /// Returns nothing if the file is damaged, locked or not music.
    virtual std::optional<TrackMetadata> readMetadata(const QString &path) = 0;
    /// Identifies the content regardless of name and place. Empty on failure.
    virtual QByteArray contentHash(const QString &path) = 0;

    /// Stores a picture in the artwork cache and returns its key, or an empty
    /// string if the data is not a usable picture.
    virtual QString cacheArtwork(const QByteArray &data) = 0;
    /// The content of a cover image lying next to the music, if there is one.
    virtual QByteArray folderArtwork(const QString &folderPath) = 0;
};

} // namespace tempest
