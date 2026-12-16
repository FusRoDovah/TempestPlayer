#include "ArtworkCache.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QImageReader>
#include <QPainter>
#include <QSaveFile>

namespace tempest {
namespace {

constexpr int kMaxSide = 600; // Sharp at the largest size shown, also at 200% scaling.

} // namespace

QString ArtworkCache::pathFor(const QString &key) const
{
    return m_folder + u'/' + key.left(2) + u'/' + key + QStringLiteral(".jpg");
}

QString ArtworkCache::store(const QByteArray &data) const
{
    if (data.isEmpty())
        return {};
    const QString key = QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex().left(40));
    const QString path = pathFor(key);
    if (QFileInfo::exists(path))
        return key;

    QBuffer buffer;
    buffer.setData(data);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    reader.setAutoTransform(true);
    const QSize size = reader.size();
    if (size.isValid() && (size.width() > kMaxSide || size.height() > kMaxSide))
        reader.setScaledSize(size.scaled(kMaxSide, kMaxSide, Qt::KeepAspectRatio));
    const QImage picture = reader.read();
    if (picture.isNull())
        return {};

    // JPEG has no transparency; without this, clear areas could turn black.
    QImage opaque(picture.size(), QImage::Format_RGB32);
    opaque.fill(Qt::white);
    QPainter(&opaque).drawImage(0, 0, picture);

    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || !opaque.save(&file, "JPEG", 88) || !file.commit())
        return {};
    return key;
}

} // namespace tempest
