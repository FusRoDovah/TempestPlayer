#pragma once

#include <QString>

namespace tempest {

/// What the name of a video file and its folders say about the video.
struct VideoName {
    enum class Kind { Other, Film, Episode };

    Kind kind = Kind::Other;
    QString title;        ///< Of the film or series; empty for other videos.
    int year = 0;         ///< Of a film; 0 if not stated.
    int season = 1;       ///< 0 for specials.
    bool seasonStated = false;
    double episode = 0;   ///< There are episodes such as 12.5.
    int lastEpisode = 0;  ///< If the file has several episodes; otherwise 0.
    QString episodeTitle; ///< Empty if not stated.

    bool isEpisode() const { return kind == Kind::Episode; }
    /// For example "13" or "1-2".
    QString episodeNumber() const;
    /// For example "E13 · The Visitors".
    QString episodeLabel() const;
    /// The whole name, such as "Slime S1 E13 · The Visitors" or
    /// "Metropolis (1927)". Empty for other videos.
    QString label() const;
};

/// Reads names such as "Show.S01E02.Title.1080p.mkv", "[Group] Show - 02.mkv",
/// "Show/Season 1/02 - Title.mkv" and "Film (1927).mkv". A name that could
/// mean something else stays an "other" video.
VideoName readVideoName(const QString &path);

/// The same for spellings that differ only in case, spaces and punctuation.
QString videoTitleKey(const QString &title);

} // namespace tempest
