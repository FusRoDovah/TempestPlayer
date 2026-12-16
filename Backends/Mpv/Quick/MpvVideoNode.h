#pragma once

#include "MpvHandle.h"

#include <QObject>
#include <QSGSimpleTextureNode>
#include <QSize>

#include <wrl/client.h>

#include <memory>

struct ID3D11Texture2D;
struct mpv_render_context;
class QQuickWindow;

namespace tempest {

/// Carries "a new frame is ready" from mpv's threads to the GUI thread.
class MpvFrameNotifier : public QObject {
    Q_OBJECT
signals:
    void frameReady();
};

/// Owns mpv's renderer and the texture it draws into. Created, used and
/// destroyed on Qt Quick's render thread, which also runs mpv's rendering, so
/// only one thread ever uses the Direct3D device context.
class MpvVideoNode : public QObject, public QSGSimpleTextureNode {
    Q_OBJECT

public:
    MpvVideoNode(QQuickWindow *window, MpvHandle mpv, std::shared_ptr<MpvFrameNotifier> notifier);
    ~MpvVideoNode() override;

    bool isValid() const { return m_renderer != nullptr; }
    bool resize(const QSize &pixels);

private:
    void renderFrame();

    QQuickWindow *m_window;
    MpvHandle m_mpv;
    std::shared_ptr<MpvFrameNotifier> m_notifier;
    mpv_render_context *m_renderer = nullptr;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_texture;
    std::unique_ptr<QSGTexture> m_qtTexture; // Wraps m_texture.
    QSize m_size;
    bool m_redraw = false;
};

} // namespace tempest
