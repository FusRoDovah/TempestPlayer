#include "MpvVideoNode.h"

#include <QLoggingCategory>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QSGTexture>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <d3d11.h>
#include <wrl/client.h>

#include <mpv/render_d3d11.h>

using Microsoft::WRL::ComPtr;

namespace tempest {
namespace {

Q_LOGGING_CATEGORY(lcVideo, "tempest.mpv.video")

ID3D11Device *deviceOf(QQuickWindow *window)
{
    const QSGRendererInterface *renderer = window->rendererInterface();
    if (renderer->graphicsApi() != QSGRendererInterface::Direct3D11)
        return nullptr;
    return static_cast<ID3D11Device *>(
        renderer->getResource(window, QSGRendererInterface::DeviceResource));
}

} // namespace

MpvVideoNode::MpvVideoNode(QQuickWindow *window, MpvHandle mpv,
                           std::shared_ptr<MpvFrameNotifier> notifier)
    : m_window(window), m_mpv(std::move(mpv)), m_notifier(std::move(notifier))
{
    mpv_d3d11_init_params d3d11{deviceOf(window)};
    if (!d3d11.device) {
        qCCritical(lcVideo, "Video needs the Direct3D 11 graphics backend");
        return;
    }
    mpv_render_param params[] = {
        {MPV_RENDER_PARAM_API_TYPE, const_cast<char *>(MPV_RENDER_API_TYPE_D3D11)},
        {MPV_RENDER_PARAM_D3D11_INIT_PARAMS, &d3d11},
        {MPV_RENDER_PARAM_INVALID, nullptr},
    };
    if (const int error = mpv_render_context_create(&m_renderer, m_mpv.get(), params); error < 0) {
        qCCritical(lcVideo, "Could not create mpv's renderer: %s", mpv_error_string(error));
        m_renderer = nullptr;
        return;
    }
    mpv_render_context_set_update_callback(
        m_renderer,
        [](void *target) { emit static_cast<MpvFrameNotifier *>(target)->frameReady(); },
        m_notifier.get());

    connect(window, &QQuickWindow::beforeRendering, this, &MpvVideoNode::renderFrame,
            Qt::DirectConnection);
    connect(window, &QQuickWindow::frameSwapped, this,
            [this] { mpv_render_context_report_swap(m_renderer); }, Qt::DirectConnection);
}

MpvVideoNode::~MpvVideoNode()
{
    // The renderer must go before mpv, which m_mpv may be keeping alive.
    if (m_renderer)
        mpv_render_context_free(m_renderer);
}

bool MpvVideoNode::resize(const QSize &pixels)
{
    if (m_size == pixels)
        return true;

    D3D11_TEXTURE2D_DESC description{};
    description.Width = static_cast<UINT>(pixels.width());
    description.Height = static_cast<UINT>(pixels.height());
    description.MipLevels = 1;
    description.ArraySize = 1;
    description.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    description.SampleDesc.Count = 1;
    description.Usage = D3D11_USAGE_DEFAULT;
    description.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

    ComPtr<ID3D11Texture2D> texture;
    const HRESULT result = deviceOf(m_window)->CreateTexture2D(&description, nullptr, &texture);
    if (FAILED(result)) {
        qCCritical(lcVideo, "Could not create a %dx%d video texture (0x%08lx)", pixels.width(),
                   pixels.height(), static_cast<unsigned long>(result));
        return false;
    }

    // The old wrapper must outlive setTexture(), which still refers to it.
    std::unique_ptr<QSGTexture> wrapper(
        QNativeInterface::QSGD3D11Texture::fromNative(texture.Get(), m_window, pixels));
    if (!wrapper)
        return false;
    setTexture(wrapper.get());
    m_qtTexture = std::move(wrapper);
    m_texture = texture;
    m_size = pixels;
    m_redraw = true;
    return true;
}

void MpvVideoNode::renderFrame()
{
    const bool hasNewFrame = mpv_render_context_update(m_renderer) & MPV_RENDER_UPDATE_FRAME;
    if (!hasNewFrame && !m_redraw)
        return;
    m_redraw = false;

    mpv_d3d11_fbo target{m_texture.Get()};
    int blockForTargetTime = 0; // Never hold up the user interface.
    mpv_render_param params[] = {
        {MPV_RENDER_PARAM_D3D11_FBO, &target},
        {MPV_RENDER_PARAM_BLOCK_FOR_TARGET_TIME, &blockForTargetTime},
        {MPV_RENDER_PARAM_INVALID, nullptr},
    };

    // mpv changes device state that Qt caches; these calls make Qt reset it.
    m_window->beginExternalCommands();
    const int error = mpv_render_context_render(m_renderer, params);
    m_window->endExternalCommands();
    if (error < 0)
        qCWarning(lcVideo, "Rendering failed: %s", mpv_error_string(error));
}

} // namespace tempest
