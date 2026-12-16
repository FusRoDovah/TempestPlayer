#pragma once

#include "Library/LibraryTypes.h"

namespace tempest {

/// Reads tags and audio properties. Returns nothing for unusable files.
std::optional<TrackMetadata> readTags(const QString &path);

} // namespace tempest
