#pragma once

#include <QString>

namespace tempest {

/// What a website calls an episode.
struct EpisodeLabel {
    int season = 0; ///< 0 if not stated.
    int number = 0; ///< 0 for specials, recaps such as 12.5, and unclear names.
    bool operator==(const EpisodeLabel &) const = default;
};

/// Understands "Episode 5: Title", "S2 E5", "Ep. 5", "5 - Title" and "第5話".
EpisodeLabel readEpisodeLabel(const QString &text);

/// "Name" for "Name (Dub)", which is no other anime.
QString withoutDubNote(const QString &title);

} // namespace tempest
