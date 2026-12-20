#pragma once

#include <QString>

namespace tempest {

/// How a line in Korean or in Japanese kana is read, in Latin letters. Korean
/// follows the Revised Romanization, kana the Hepburn system with long vowels
/// as they are spelled. Empty if there is nothing to convert, or if the line
/// has Chinese characters, whose reading needs a dictionary.
QString latinReading(const QString &line);

} // namespace tempest
