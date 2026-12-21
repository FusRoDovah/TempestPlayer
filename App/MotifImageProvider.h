#pragma once

#include "MotifArt.h"

#include <QMutex>
#include <QQuickImageProvider>

namespace tempest {

/// image://motif/<key>/<part>: one part of the theme's background art (ThemeArt.qml), drawn at the
/// size QML asks for, so it is sharp at any window size. Asked from loader threads, so it keeps
/// its own copy of the parts.
class MotifImageProvider final : public QQuickImageProvider {
public:
    MotifImageProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}

    void setParts(const QString &key, const QList<MotifPart> &parts)
    {
        const QMutexLocker lock(&m_mutex);
        m_key = key;
        m_parts = parts;
    }

    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override
    {
        const QString key = id.section(QLatin1Char('/'), 0, 0);
        bool ok = false;
        const int index = id.section(QLatin1Char('/'), 1, 1).toInt(&ok);
        MotifPart part;
        {
            const QMutexLocker lock(&m_mutex);
            if (key != m_key || !ok || index < 0 || index >= m_parts.size())
                return {};
            part = m_parts.at(index);
        }
        const QSize wanted = requestedSize.isValid() && !requestedSize.isEmpty()
            ? requestedSize : part.box.size().toSize();
        QImage image = motif::render(part, wanted);
        if (size)
            *size = image.size();
        return image;
    }

private:
    QMutex m_mutex;
    QString m_key;
    QList<MotifPart> m_parts;
};

} // namespace tempest
