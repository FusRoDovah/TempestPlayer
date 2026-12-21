#include "AvifImagePlugin.h"

#include <QImage>
#include <QIODevice>

#include <avif/avif.h>

#include <memory>

namespace tempest {
namespace {

constexpr qint64 kLargestFile = 64 * 1024 * 1024;
constexpr uint32_t kLargestSide = 16384;

} // namespace

bool AvifHandler::canRead(QIODevice *device)
{
    if (!device)
        return false;
    // An ISO media file whose "ftyp" box names AVIF among its brands.
    const QByteArray start = device->peek(64);
    if (start.size() < 16 || start.mid(4, 4) != "ftyp")
        return false;
    const qsizetype boxSize = qsizetype(quint8(start[0])) << 24 | qsizetype(quint8(start[1])) << 16 | qsizetype(quint8(start[2])) << 8 | quint8(start[3]);
    const QByteArray box = start.left(std::min(boxSize, start.size()));
    for (qsizetype at = 8; at + 4 <= box.size(); at += at == 8 ? 8 : 4) { // The major brand, then the compatible ones.
        const QByteArray brand = box.mid(at, 4);
        if (brand == "avif" || brand == "avis")
            return true;
    }
    return false;
}

bool AvifHandler::canRead() const
{
    if (!canRead(device()))
        return false;
    setFormat("avif");
    return true;
}

bool AvifHandler::read(QImage *image)
{
    if (!image || !device() || device()->size() > kLargestFile)
        return false;
    const QByteArray data = device()->read(kLargestFile);
    const std::unique_ptr<avifDecoder, decltype(&avifDecoderDestroy)> decoder(avifDecoderCreate(), &avifDecoderDestroy);
    if (!decoder)
        return false;
    decoder->imageDimensionLimit = kLargestSide;
    decoder->ignoreExif = AVIF_TRUE;
    decoder->ignoreXMP = AVIF_TRUE;
    if (avifDecoderSetIOMemory(decoder.get(), reinterpret_cast<const uint8_t *>(data.constData()), size_t(data.size())) != AVIF_RESULT_OK
        || avifDecoderParse(decoder.get()) != AVIF_RESULT_OK || avifDecoderNextImage(decoder.get()) != AVIF_RESULT_OK)
        return false;

    const avifImage *picture = decoder->image;
    QImage result(int(picture->width), int(picture->height), QImage::Format_RGBA8888);
    if (result.isNull())
        return false;
    avifRGBImage rgb;
    avifRGBImageSetDefaults(&rgb, picture);
    rgb.format = AVIF_RGB_FORMAT_RGBA;
    rgb.depth = 8;
    rgb.pixels = result.bits();
    rgb.rowBytes = uint32_t(result.bytesPerLine());
    if (avifImageYUVToRGB(picture, &rgb) != AVIF_RESULT_OK)
        return false;
    *image = picture->alphaPlane ? std::move(result) : result.convertToFormat(QImage::Format_RGB32);
    return true;
}

QImageIOPlugin::Capabilities AvifImagePlugin::capabilities(QIODevice *device, const QByteArray &format) const
{
    if (format == "avif")
        return CanRead;
    if (!format.isEmpty() || !device || !device->isReadable())
        return {};
    return AvifHandler::canRead(device) ? CanRead : Capabilities();
}

QImageIOHandler *AvifImagePlugin::create(QIODevice *device, const QByteArray &format) const
{
    auto *handler = new AvifHandler;
    handler->setDevice(device);
    handler->setFormat(format.isEmpty() ? QByteArrayLiteral("avif") : format);
    return handler;
}

} // namespace tempest
