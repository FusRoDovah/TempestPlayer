#include "MpvVideoItem.h"

#include "MpvVideoNode.h"

#include <QQuickWindow>

namespace tempest {

MpvVideoItem::MpvVideoItem(QQuickItem *parent)
    : QQuickItem(parent),
      m_notifier(new MpvFrameNotifier, [](MpvFrameNotifier *notifier) { notifier->deleteLater(); })
{
    setFlag(ItemHasContents);
    connect(m_notifier.get(), &MpvFrameNotifier::frameReady, this, &QQuickItem::update,
            Qt::QueuedConnection);
}

void MpvVideoItem::setMpv(MpvHandle mpv)
{
    Q_ASSERT(!m_mpv);
    m_mpv = std::move(mpv);
    update();
}

// Runs on the render thread while the GUI thread is blocked.
QSGNode *MpvVideoItem::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *)
{
    auto *node = static_cast<MpvVideoNode *>(oldNode);
    const QSize pixels = (size() * window()->effectiveDevicePixelRatio()).toSize();
    if (!m_mpv || m_failed || pixels.isEmpty()) {
        delete node;
        return nullptr;
    }

    const bool isNew = !node;
    if (isNew)
        node = new MpvVideoNode(window(), m_mpv, m_notifier);
    if (!node->isValid() || !node->resize(pixels)) {
        delete node;
        m_failed = true;
        emit rendererFailed();
        return nullptr;
    }
    if (isNew)
        emit rendererReady();
    node->setRect(boundingRect());
    node->markDirty(QSGNode::DirtyMaterial);
    return node;
}

} // namespace tempest
