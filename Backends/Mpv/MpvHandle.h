#pragma once

#include <mpv/client.h>

#include <memory>

namespace tempest {

/// Shared because the video renderer lives on Qt's render thread and must be
/// destroyed before mpv itself.
using MpvHandle = std::shared_ptr<mpv_handle>;

/// Starts an mpv core that renders through the libmpv API and ignores the
/// user's own mpv configuration. Returns null on failure.
/// Headless mode has no video or audio output and is meant for tests.
enum class MpvMode { Normal, Headless };
MpvHandle createMpv(MpvMode mode = MpvMode::Normal);

} // namespace tempest
