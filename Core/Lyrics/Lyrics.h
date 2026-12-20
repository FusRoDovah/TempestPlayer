#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

namespace tempest {

struct LyricLine {
    qint64 startMs = -1; ///< -1 if the lyrics have no times.
    QString text;        ///< Several lines if they belong to the same time, such as a translation.
    bool operator==(const LyricLine &) const = default;
};

/// Reads lyrics, with or without the times of the LRC format. Either every
/// line has a time, in order, or none has.
QList<LyricLine> parseLyrics(const QString &text);

/// Finds out how a lyrics file is encoded.
QString decodeLyrics(const QByteArray &bytes);

} // namespace tempest
