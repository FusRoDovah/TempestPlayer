#include "MediaFiles.h"

#include "TagReader.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>

#include <algorithm>

namespace tempest {

std::optional<TrackMetadata> MediaFiles::readMetadata(const QString &path)
{
    return readTags(path);
}

QByteArray MediaFiles::contentHash(const QString &path)
{
    // Three samples are enough to tell music files of equal size apart, and
    // stay fast on network drives.
    constexpr qint64 sampleSize = 64 * 1024;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    QCryptographicHash hash(QCryptographicHash::Blake2b_160);
    const qint64 last = std::max<qint64>(0, file.size() - sampleSize);
    for (const qint64 offset : {qint64(0), last / 2, last}) {
        if (!file.seek(offset))
            return {};
        hash.addData(file.read(sampleSize));
    }
    return file.error() == QFileDevice::NoError ? hash.result().toHex() : QByteArray();
}

QString MediaFiles::cacheArtwork(const QByteArray &data)
{
    return m_artwork.store(data);
}

QByteArray MediaFiles::folderArtwork(const QString &folderPath)
{
    constexpr qint64 maxBytes = 20 * 1024 * 1024;
    static const QStringList names{
        QStringLiteral("cover.jpg"),  QStringLiteral("cover.png"),  QStringLiteral("cover.jpeg"),
        QStringLiteral("folder.jpg"), QStringLiteral("folder.png"), QStringLiteral("front.jpg"),
        QStringLiteral("front.png"),  QStringLiteral("album.jpg"),  QStringLiteral("album.png"),
    };
    const QDir folder(folderPath);
    for (const QString &name : names) {
        QFile file(folder.filePath(name));
        if (file.exists() && file.size() <= maxBytes && file.open(QIODevice::ReadOnly))
            return file.readAll();
    }
    return {};
}

} // namespace tempest
