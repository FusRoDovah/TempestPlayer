#include "MpvVideoSurface.h"

#include <QLoggingCategory>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QPointer>

#include <mpv/render_gl.h>

namespace tempest {
namespace {

Q_LOGGING_CATEGORY(lcVideo, "tempest.mpv.video")

/// Lives on Qt Quick's render thread, with its OpenGL context current.
class SurfaceRenderer final : public QQuickFramebufferObject::Renderer {
public:
    explicit SurfaceRenderer(MpvVideoSurface *surface) : m_surface(surface) {}

    ~SurfaceRenderer() override
    {
        // The renderer must go before mpv, which m_mpv may be keeping alive.
        if (m_renderer)
            mpv_render_context_free(m_renderer);
    }

    void synchronize(QQuickFramebufferObject *item) override
    {
        if (!m_mpv)
            m_mpv = static_cast<MpvVideoSurface *>(item)->mpv();
        if (m_mpv && !m_renderer && !m_failed)
            start();
    }

    QOpenGLFramebufferObject *createFramebufferObject(const QSize &size) override
    {
        m_redraw = true;
        return new QOpenGLFramebufferObject(size);
    }

    void render() override
    {
        if (!m_renderer)
            return;
        // Without a new frame, mpv can draw black instead of the last one.
        const bool hasNewFrame = mpv_render_context_update(m_renderer) & MPV_RENDER_UPDATE_FRAME;
        if (!hasNewFrame && !m_redraw)
            return;
        m_redraw = false;
        const QOpenGLFramebufferObject *target = framebufferObject();
        mpv_opengl_fbo fbo{int(target->handle()), target->width(), target->height(), 0};
        int flip = 0;
        int blockForTargetTime = 0; // Never hold up the user interface.
        mpv_render_param params[] = {
            {MPV_RENDER_PARAM_OPENGL_FBO, &fbo},
            {MPV_RENDER_PARAM_FLIP_Y, &flip},
            {MPV_RENDER_PARAM_BLOCK_FOR_TARGET_TIME, &blockForTargetTime},
            {MPV_RENDER_PARAM_INVALID, nullptr},
        };
        if (const int error = mpv_render_context_render(m_renderer, params); error < 0)
            qCWarning(lcVideo, "Rendering failed: %s", mpv_error_string(error));
    }

private:
    void start()
    {
        mpv_opengl_init_params gl{
            [](void *, const char *name) { return reinterpret_cast<void *>(QOpenGLContext::currentContext()->getProcAddress(name)); },
            nullptr};
        mpv_render_param params[] = {
            {MPV_RENDER_PARAM_API_TYPE, const_cast<char *>(MPV_RENDER_API_TYPE_OPENGL)},
            {MPV_RENDER_PARAM_OPENGL_INIT_PARAMS, &gl},
            {MPV_RENDER_PARAM_INVALID, nullptr},
        };
        if (const int error = mpv_render_context_create(&m_renderer, m_mpv.get(), params); error < 0) {
            qCCritical(lcVideo, "Could not create mpv's renderer: %s", mpv_error_string(error));
            m_renderer = nullptr;
            m_failed = true;
            emit m_surface->rendererFailed();
            return;
        }
        // Called on mpv's threads; the surface outlives its renderer.
        mpv_render_context_set_update_callback(
            m_renderer, [](void *surface) { emit static_cast<MpvVideoSurface *>(surface)->frameReady(); }, m_surface);
        emit m_surface->rendererReady();
    }

    MpvVideoSurface *m_surface;
    MpvHandle m_mpv;
    mpv_render_context *m_renderer = nullptr;
    bool m_redraw = false;
    bool m_failed = false;
};

} // namespace

MpvVideoSurface::MpvVideoSurface(QQuickItem *parent) : QQuickFramebufferObject(parent)
{
    connect(this, &MpvVideoSurface::frameReady, this, &QQuickItem::update, Qt::QueuedConnection);
    connect(this, &MpvVideoSurface::rendererReady, this, [this] {
        // If the system took the graphics away from an app in the background, mpv
        // drops the video track, so it has to be chosen again.
        if (m_hadRenderer) {
            mpv_command_string(m_mpv.get(), "set vid auto");
            int64_t video = 0;
            if (mpv_get_property(m_mpv.get(), "vid", MPV_FORMAT_INT64, &video) >= 0) // Not while music plays.
                mpv_command_string(m_mpv.get(), "seek 0 relative+exact"); // Draws, also while paused.
        }
        m_hadRenderer = true;
    }, Qt::QueuedConnection);
}

void MpvVideoSurface::setMpv(MpvHandle mpv)
{
    Q_ASSERT(!m_mpv);
    m_mpv = std::move(mpv);
    update();
}

QQuickFramebufferObject::Renderer *MpvVideoSurface::createRenderer() const
{
    return new SurfaceRenderer(const_cast<MpvVideoSurface *>(this));
}

} // namespace tempest
