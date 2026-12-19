#include "MpvHandle.h"

#include <QLoggingCategory>

namespace tempest {
namespace {

Q_LOGGING_CATEGORY(lcMpv, "tempest.mpv")

} // namespace

MpvHandle createMpv(MpvMode mode)
{
    MpvHandle mpv(mpv_create(), [](mpv_handle *handle) {
        if (handle)
            mpv_terminate_destroy(handle);
    });
    if (!mpv) {
        qCCritical(lcMpv, "Could not create the mpv core");
        return nullptr;
    }

    const bool headless = mode == MpvMode::Headless;
    const char *const options[][2] = {
        {"vo", headless ? "null" : "libmpv"},
        {"ao", headless ? "null" : "wasapi"},
        {"audio-display", "no"}, // Cover art is shown by our own interface.
        {"hwdec", "d3d11va"},
        // Frames are drawn when Qt draws, without waiting; mpv must not hand
        // them out early then, or the picture stutters. See render.h.
        {"video-timing-offset", "0"},
        {"idle", "yes"},
        {"prefetch-playlist", "yes"}, // Opens the next track early, for no gap.
        {"config", "no"},
        {"load-scripts", "no"},
        {"ytdl", "no"},
        {"network-timeout", "20"},
        {"stream-lavf-o", "reconnect_streamed=1"}, // Radio goes on after a short failure.
        {"osc", "no"},
        {"media-controls", "no"}, // Our own cover the whole application.
        {"osd-level", "0"},
        {"input-default-bindings", "no"},
        {"terminal", "no"},
    };
    for (const auto &[name, value] : options) {
        if (const int error = mpv_set_option_string(mpv.get(), name, value); error < 0)
            qCWarning(lcMpv, "Option %s=%s: %s", name, value, mpv_error_string(error));
    }
    if (const int error = mpv_initialize(mpv.get()); error < 0) {
        qCCritical(lcMpv, "Could not start mpv: %s", mpv_error_string(error));
        return nullptr;
    }
    return mpv;
}

} // namespace tempest
