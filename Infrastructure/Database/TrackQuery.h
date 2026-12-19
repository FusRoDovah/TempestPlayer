#pragma once

#include "Database.h"
#include "Library/LibraryTypes.h"

namespace tempest {

/// Selects the columns readTrack() expects, from tracks `t` that have a file.
/// Continue with more joins, WHERE or ORDER BY.
QString selectTracks();
/// The number of columns selectTracks() returns, before any extra ones.
inline constexpr int kTrackColumns = 15;
/// The names of a track's artists as one text for readNames().
QString selectNames(const QString &trackId);
QStringList readNames(const QString &names);
/// The same, with further columns for the caller.
QString selectTracksAnd(const QString &extraColumns);

TrackItem readTrack(const Statement &row);

/// Upper and lower case name the same file on Windows.
QString pathKey(const QString &path);

} // namespace tempest
