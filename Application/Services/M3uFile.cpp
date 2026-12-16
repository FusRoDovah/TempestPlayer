#include "M3uFile.h"

#include <QDir>
#include <QStringDecoder>
#include <QUrl>

namespace tempest {

QStringList parseM3u(const QByteArray &content, const QString &folder)
{
    // Plain .m3u files from older programs use the system's own encoding.
    QStringDecoder utf8(QStringDecoder::Utf8);
    QString text = utf8(content);
    if (utf8.hasError())
        text = QString::fromLocal8Bit(content);

    QStringList paths;
    const QDir base(folder);
    for (const QString &line : text.split(u'\n')) {
        const QString entry = line.trimmed();
        if (entry.isEmpty() || entry.startsWith(u'#'))
            continue;
        if (entry.startsWith(QLatin1String("file:"), Qt::CaseInsensitive))
            paths.append(QUrl(entry).toLocalFile());
        else if (!entry.contains(QLatin1String("://")))
            paths.append(QDir::cleanPath(base.absoluteFilePath(QDir::fromNativeSeparators(entry))));
    }
    return paths;
}

QByteArray writeM3u(const QList<TrackItem> &tracks, const QString &folder)
{
    QString text = QStringLiteral("#EXTM3U\n");
    const QDir base(folder);
    for (const TrackItem &track : tracks) {
        QString name = track.artist.isEmpty() ? track.title : track.artist + QStringLiteral(" - ") + track.title;
        name.replace(u'\n', u' ').replace(u'\r', u' ');
        const QString relative = base.relativeFilePath(track.path);
        const bool isBelow = !relative.startsWith(QLatin1String("..")) && QDir::isRelativePath(relative);
        text += QStringLiteral("#EXTINF:%1,%2\n%3\n")
                    .arg(QString::number((track.durationMs + 500) / 1000), name,
                         QDir::toNativeSeparators(isBelow ? relative : track.path));
    }
    return text.toUtf8();
}

} // namespace tempest
