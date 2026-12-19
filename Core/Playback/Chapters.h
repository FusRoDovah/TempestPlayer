#pragma once

#include <QList>
#include <QString>

namespace tempest {

struct Chapter {
    QString title;
    qint64 startMs = 0;
    bool operator==(const Chapter &) const = default;
};

/// Chapters written into a video's description, the way YouTube finds them:
/// lines that start or end with a time, beginning at 0:00, at least three of
/// them, each later than the one before. Otherwise there are none.
QList<Chapter> chaptersFromDescription(const QString &text);

/// Chapters from the ".info.json" file that yt-dlp writes next to a download.
QList<Chapter> chaptersFromInfoJson(const QByteArray &json);

} // namespace tempest
