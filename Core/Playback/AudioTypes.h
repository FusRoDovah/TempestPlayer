#pragma once

#include <QString>

#include <array>

namespace tempest {

/// A sound output of this computer.
struct AudioDevice {
    QString id; ///< Stays the same between starts.
    QString name;
    bool operator==(const AudioDevice &) const = default;
};

/// The middle of each equalizer band in Hz. The bands are one octave wide.
inline constexpr std::array kEqualizerFrequencies{31, 62, 125, 250, 500, 1000, 2000, 4000, 8000, 16000};
inline constexpr double kEqualizerLimitDb = 12;
/// How much to raise or lower each band, in dB. All zero changes nothing.
using EqualizerGains = std::array<double, kEqualizerFrequencies.size()>;

} // namespace tempest
