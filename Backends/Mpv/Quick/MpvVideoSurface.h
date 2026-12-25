#pragma once

#include "MpvHandle.h"

#include <QQuickFramebufferObject>

namespace tempest {

/// Shows mpv's video inside a Qt Quick scene drawn with OpenGL, as on Android.
/// The counterpart of MpvVideoItem, which needs Direct3D 11.
class MpvVideoSurface : public QQuickFramebufferObject {
    Q_OBJECT

public:
    explicit MpvVideoSurface(QQuickItem *parent = nullptr);

    /// Call once, before a file is loaded: mpv needs the renderer to exist
    /// when it opens the video output.
    void setMpv(MpvHandle mpv);
    MpvHandle mpv() const { return m_mpv; }

    Renderer *createRenderer() const override;

signals:
    /// mpv can now be given a file. Again each time the system took the
    /// graphics away in the meantime.
    void rendererReady();
    void rendererFailed();
    void frameReady();

private:
    MpvHandle m_mpv;
    bool m_hadRenderer = false;
};

} // namespace tempest
