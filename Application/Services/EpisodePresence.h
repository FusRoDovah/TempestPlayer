#pragma once

#include "Controllers/AnimeController.h"
#include "Playback/StreamRequest.h"

#include <QObject>

namespace tempest {

class PlaybackController;
class PresenceController;
class VideoController;

/// Tells the presence which episode of which series is playing, from the
/// library or from an extension, with the public cover if it is a known anime.
class EpisodePresence : public QObject {
    Q_OBJECT

public:
    /// All must outlive the object.
    EpisodePresence(PlaybackController &player, VideoController &videos, AnimeController &anime, PresenceController &presence,
                    QObject *parent = nullptr);

    /// This is about to play.
    void expect(const StreamRequest &stream);

private:
    void update();

    PlaybackController &m_player;
    VideoController &m_videos;
    AnimeController &m_anime;
    PresenceController &m_presence;
    StreamRequest m_stream;
    std::optional<AnimeController::Identified> m_found; ///< What the stream is.
};

} // namespace tempest
