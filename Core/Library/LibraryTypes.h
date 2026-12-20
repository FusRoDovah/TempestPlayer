#pragma once

#include "Library/VideoName.h"

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

#include <optional>

namespace tempest {

/// What a music file says about itself. Empty or zero means "not stated".
struct TrackMetadata {
    QString title;
    QStringList artists;
    QString albumArtist;
    QString album;
    QStringList genres;
    bool isCompilation = false;
    int year = 0;
    int discNumber = 0;
    int trackNumber = 0;
    std::optional<double> trackGain;
    std::optional<double> trackPeak;
    std::optional<double> albumGain;
    std::optional<double> albumPeak;

    QString codec; ///< For example "FLAC" or "MP3".
    qint64 durationMs = 0;
    int bitrate = 0; ///< kbit/s
    int sampleRate = 0;
    int bitDepth = 0;
    int channels = 0;

    QByteArray artwork; ///< The embedded front cover in its original format.
};

struct VideoMetadata {
    qint64 durationMs = 0;
    int width = 0;
    int height = 0;
    QString codec; ///< FFmpeg's name, such as "hevc".
    QByteArray picture; ///< A frame from the video as JPEG; may be empty.
};

struct FileStamp {
    QString path;
    qint64 sizeBytes = 0;
    qint64 modifiedMs = 0;
};

struct LibraryFolder {
    QString id;
    QString path;
};

/// A file the library already knows.
struct KnownFile {
    QString id;
    QString entityId;
    FileStamp stamp;
    bool missing = false;
    bool isVideo = false;
};

enum class GroupKind { Album, Artist, Genre };

/// An album, artist or genre as shown in a list.
struct GroupItem {
    QString id;
    QString title;
    QString subtitle;   ///< The album artist; empty if unknown or for other kinds.
    bool variousArtists = false; ///< An album by several artists.
    QString artworkKey; ///< Empty if there is no picture.
    int year = 0;
    int trackCount = 0;
    qint64 durationMs = 0;
};

struct TrackItem {
    QString id;
    QString title;
    QString artist;
    QString album;
    QString path;
    QString codec;
    QString artworkKey;
    int discNumber = 0;
    int trackNumber = 0;
    int sampleRate = 0;
    int bitDepth = 0;
    qint64 durationMs = 0;
    std::optional<double> trackGain; ///< ReplayGain in dB.
    std::optional<double> albumGain;
    QStringList artists; ///< Each name of `artist`; empty outside the library.
};

/// An artist as the library knows the name.
struct ArtistRef {
    QString id;
    QString name;
};

struct VideoItem {
    QString id;
    QString title;
    QString path;
    QString codec;
    QString artworkKey;
    int width = 0;
    int height = 0;
    qint64 durationMs = 0;
    qint64 positionMs = 0;   ///< Where to continue; 0 for the beginning.
    qint64 lastWatchedMs = 0; ///< When; 0 if never.
    bool watched = false;    ///< Was played to its end at least once.
    VideoName name;          ///< What the file and folder names say.
};

struct LibraryFilter {
    QString text;  ///< Every word must appear in the title, artist or album.
    QString codec; ///< Empty for all formats.
    QString artistId; ///< Empty for all artists.
};

struct GroupRef {
    GroupKind kind = GroupKind::Album;
    QString id;
};

struct FormatCount {
    QString codec;
    int trackCount = 0;
};

} // namespace tempest
