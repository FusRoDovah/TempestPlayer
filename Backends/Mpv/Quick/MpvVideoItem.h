#pragma once

#include "MpvHandle.h"

#include <QQuickItem>

namespace tempest {

class MpvFrameNotifier;

/// Shows mpv's video inside a Qt Quick scene. Other items can be drawn on top.
/// Requires Qt Quick's Direct3D 11 backend, the default on Windows.
class MpvVideoItem : public QQuickItem {
    Q_OBJECT

public:
    explicit MpvVideoItem(QQuickItem *parent = nullptr);

    /// Call once, before a file is loaded: mpv needs the renderer to exist
    /// when it opens the video output.
    void setMpv(MpvHandle mpv);

signals:
    /// mpv can now be given a file.
    void rendererReady();
    void rendererFailed();

protected:
    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *data) override;

private:
    MpvHandle m_mpv;
    std::shared_ptr<MpvFrameNotifier> m_notifier;
    bool m_failed = false;
};

} // namespace tempest
