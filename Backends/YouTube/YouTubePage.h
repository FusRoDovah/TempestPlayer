#pragma once

#include "Playback/YouTubeLink.h"

#include <QByteArray>

namespace tempest {

struct YouTubePageOptions {
    YouTubeLink link;
    double volume = 1.0;
    double speed = 1.0;
    bool startPaused = false;
};

/// A web page that contains only YouTube's player. It reports to its own
/// address and is controlled through these functions:
/// tp.play(), tp.pause(), tp.seek(number, seconds), tp.volume(percent) and
/// tp.speed(rate).
QByteArray youTubePage(const YouTubePageOptions &options);

} // namespace tempest
