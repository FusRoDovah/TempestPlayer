#include "MpvHandle.h"

#include <QLoggingCategory>

#ifdef Q_OS_ANDROID
#include <QJniEnvironment>

/// Of FFmpeg, inside libmpv: the video decoder and the sound output are in Java.
extern "C" int av_jni_set_java_vm(void *vm, void *context);
#endif

namespace tempest {
namespace {

Q_LOGGING_CATEGORY(lcMpv, "tempest.mpv")

} // namespace

MpvHandle createMpv(MpvMode mode)
{
#ifdef Q_OS_ANDROID
    av_jni_set_java_vm(QJniEnvironment::javaVM(), nullptr);
    constexpr auto kSound = "audiotrack,opensles";
    constexpr auto kDecoder = "mediacodec-copy"; // The copy can be drawn into Qt's scene.
    constexpr auto kReadAhead = "64MiB"; // Phones have less memory.
#else
    constexpr auto kSound = "wasapi";
    constexpr auto kDecoder = "d3d11va";
    constexpr auto kReadAhead = "400MiB";
#endif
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
        {"ao", headless ? "null" : kSound},
        {"audio-display", "no"}, // Cover art is shown by our own interface.
        {"hwdec", kDecoder},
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
        // Online streams are often slower than they play. After running dry,
        // wait for 3 seconds of picture instead of 1, so that playback stops
        // less often; and read up to 5 minutes or this much ahead while the
        // connection is fast. Local files have no such cache.
        {"cache-pause-wait", "3"},
        {"demuxer-max-bytes", kReadAhead},
        {"cache-secs", "300"},
        {"osc", "no"},
#ifndef Q_OS_ANDROID
        {"media-controls", "no"}, // Our own cover the whole application.
#endif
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
