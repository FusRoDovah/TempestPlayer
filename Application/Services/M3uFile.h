#pragma once

#include "Library/LibraryTypes.h"

namespace tempest {

/// The local files an M3U or M3U8 playlist lists, as absolute paths. Network
/// addresses are left out.
QStringList parseM3u(const QByteArray &content, const QString &folder);

/// Writes UTF-8. Files below the folder get relative paths, so the playlist
/// keeps working when both are moved together.
QByteArray writeM3u(const QList<TrackItem> &tracks, const QString &folder);

} // namespace tempest
