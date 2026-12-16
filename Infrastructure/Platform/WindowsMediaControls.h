#pragma once

#include "Playback/IMediaControls.h"

#include <QtTypes>

#include <memory>

namespace tempest {

/// Windows' System Media Transport Controls. If Windows does not provide them,
/// every call does nothing.
class WindowsMediaControls final : public IMediaControls {
public:
    /// The window handle (HWND) must belong to this process and outlive the object.
    explicit WindowsMediaControls(quintptr window, QObject *parent = nullptr);
    ~WindowsMediaControls() override;

    void setItem(const Item &item) override;
    void clear() override;
    void setState(PlaybackState state) override;
    void setTimeline(qint64 positionMs, qint64 durationMs) override;
    void setSpeed(double speed) override;
    void setCanGoNext(bool canGoNext) override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace tempest
