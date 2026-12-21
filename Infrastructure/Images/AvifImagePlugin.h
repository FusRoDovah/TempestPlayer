#pragma once

#include <QImageIOHandler>
#include <QImageIOPlugin>

namespace tempest {

/// Reads the first picture of an AVIF file with libavif and dav1d.
class AvifHandler final : public QImageIOHandler {
public:
    bool canRead() const override;
    bool read(QImage *image) override;

    /// Whether the data starts like an AVIF file. Leaves the device where it was.
    static bool canRead(QIODevice *device);
};

class AvifImagePlugin final : public QImageIOPlugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QImageIOHandlerFactoryInterface_iid FILE "avif.json")

public:
    Capabilities capabilities(QIODevice *device, const QByteArray &format) const override;
    QImageIOHandler *create(QIODevice *device, const QByteArray &format = {}) const override;
};

} // namespace tempest
