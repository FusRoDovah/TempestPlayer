#include "EqualizerChain.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>

namespace tempest {
namespace {

QByteArray decibels(double value)
{
    return QByteArray::number(value, 'f', 2);
}

QByteArray preampText(const EqualizerGains &gains)
{
    return decibels(-equalizerPeakDb(gains)) + "dB";
}

/// One band's effect at a frequency, with the formula FFmpeg's equalizer uses.
double bandResponseDb(double bandHz, double gainDb, double frequencyHz)
{
    constexpr double sampleRate = 48000;
    const double w0 = 2 * std::numbers::pi * bandHz / sampleRate;
    const double a = std::pow(10, gainDb / 40);
    const double alpha = std::sin(w0) * std::sinh(std::numbers::ln2 / 2 * w0 / std::sin(w0));
    const std::complex<double> z = std::polar(1.0, -2 * std::numbers::pi * frequencyHz / sampleRate);
    const std::complex<double> middle = -2 * std::cos(w0) * z;
    const auto numerator = 1 + alpha * a + middle + (1 - alpha * a) * z * z;
    const auto denominator = 1 + alpha / a + middle + (1 - alpha / a) * z * z;
    return 20 * std::log10(std::abs(numerator / denominator));
}

} // namespace

double equalizerPeakDb(const EqualizerGains &gains)
{
    double peak = 0;
    // Six steps per octave from 20 Hz to 20 kHz.
    for (int step = 0; step < 60; ++step) {
        const double frequency = 20 * std::pow(2, step / 6.0);
        double sum = 0;
        for (size_t band = 0; band < gains.size(); ++band)
            sum += bandResponseDb(kEqualizerFrequencies[band], gains[band], frequency);
        peak = std::max(peak, sum);
    }
    return peak;
}

QByteArray equalizerFilter(const EqualizerGains &gains)
{
    // The highest band needs a sample rate of 32 kHz or more; only files below
    // that are converted.
    QByteArray filter = "@eq:lavfi=[aformat=sample_rates=44100|48000|88200|96000|176400|192000|352800|384000,"
                        "volume@preamp=volume=" + preampText(gains) + ":precision=float";
    for (size_t band = 0; band < gains.size(); ++band) {
        filter += ",equalizer@band" + QByteArray::number(band) + "=f=" + QByteArray::number(kEqualizerFrequencies[band])
            + ":t=o:w=1:g=" + decibels(gains[band]);
    }
    return filter + "]";
}

QList<QList<QByteArray>> equalizerCommands(const EqualizerGains &gains)
{
    QList<QList<QByteArray>> commands{{"af-command", "eq", "volume", preampText(gains), "volume@preamp"}};
    for (size_t band = 0; band < gains.size(); ++band)
        commands.append({"af-command", "eq", "g", decibels(gains[band]), "equalizer@band" + QByteArray::number(band)});
    return commands;
}

} // namespace tempest
