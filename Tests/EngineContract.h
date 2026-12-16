#pragma once

#include "Playback/IPlaybackEngine.h"

#include <memory>

/// Each engine under test provides this. The engine must play a WAV file in
/// real time without producing sound.
std::unique_ptr<tempest::IPlaybackEngine> makeEngine();
