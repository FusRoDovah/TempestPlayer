#include "MpvHandle.h"

#include <QLoggingCategory>

namespace tempest {
namespace {

Q_LOGGING_CATEGORY(lcMpv, "tempest.mpv")

} // namespace

MpvHandle createMpv()
{
    MpvHandle mpv(mpv_create(), [](mpv_handle *handle) {
        if (handle)
            mpv_terminate_destroy(handle);
    });
    if (!mpv) {
        qCCritical(lcMpv, "Could not create the mpv core");
        return nullptr;
    }

    constexpr const char *options[][2] = {
        {"vo", "libmpv"},
        {"hwdec", "d3d11va"},
        {"idle", "yes"},
        {"config", "no"},
        {"load-scripts", "no"},
        {"ytdl", "no"},
        {"osc", "no"},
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
