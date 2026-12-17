#pragma once

#include "Library/LibraryTypes.h"

namespace tempest {

/// Reads video files for the library. Used from a background thread.
class IVideoFiles {
public:
    virtual ~IVideoFiles() = default;

    /// Returns nothing if the file cannot be read or shows no moving picture.
    virtual std::optional<VideoMetadata> readVideo(const QString &path) = 0;
};

} // namespace tempest
