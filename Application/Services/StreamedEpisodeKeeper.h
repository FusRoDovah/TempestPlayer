#pragma once

#include "Playback/StreamRequest.h"

#include <QObject>

namespace tempest {

class PlaybackController;

/// Notices when a streamed episode was watched.
class StreamedEpisodeKeeper : public QObject {
    Q_OBJECT

public:
    /// The player must outlive the keeper.
    explicit StreamedEpisodeKeeper(PlaybackController &player, QObject *parent = nullptr);

    /// This is about to play.
    void expect(const StreamRequest &stream) { m_stream = stream; }

signals:
    /// Once for each time it is played.
    void watched(const tempest::StreamedEpisode &episode);

private:
    void follow();

    PlaybackController &m_player;
    StreamRequest m_stream; ///< Without an address if there is nothing to notice.
};

} // namespace tempest
