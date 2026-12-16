#include "MpvPlaybackEngine.h"

#include <QDataStream>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <numbers>

using namespace tempest;

namespace {

constexpr int kRate = 44100;

/// A tone whose phase depends only on the sample's number.
QList<qint16> tone(int first, int count, double frequency = 441.7, int rate = kRate)
{
    QList<qint16> samples(count);
    for (int i = 0; i < count; ++i)
        samples[i] = static_cast<qint16>(std::lround(12000 * std::sin(2 * std::numbers::pi * frequency * (first + i) / rate)));
    return samples;
}

QUrl writeWav(const QString &path, const QList<qint16> &samples, int rate = kRate)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return {};
    const auto bytes = quint32(samples.size() * 2);
    QDataStream out(&file);
    out.setByteOrder(QDataStream::LittleEndian);
    out.writeRawData("RIFF", 4);
    out << quint32(36 + bytes);
    out.writeRawData("WAVEfmt ", 8);
    out << quint32(16) << quint16(1) << quint16(1) << quint32(rate) << quint32(rate * 2) << quint16(2) << quint16(16);
    out.writeRawData("data", 4);
    out << bytes;
    file.write(reinterpret_cast<const char *>(samples.constData()), bytes); // Windows is little-endian.
    return QUrl::fromLocalFile(path);
}

/// An mpv core that writes its sound into a file, as 16-bit samples.
MpvHandle capturingMpv(const QString &path)
{
    const MpvHandle mpv = createMpv(MpvMode::Headless);
    mpv_set_property_string(mpv.get(), "ao", "pcm");
    mpv_set_property_string(mpv.get(), "audio-format", "s16");
    mpv_set_property_string(mpv.get(), "ao-pcm-waveheader", "no");
    mpv_set_property_string(mpv.get(), "ao-pcm-file", path.toUtf8().constData());
    return mpv;
}

QList<qint16> readSamples(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const QByteArray bytes = file.readAll();
    QList<qint16> samples(bytes.size() / 2);
    std::memcpy(samples.data(), bytes.constData(), size_t(samples.size()) * 2);
    return samples;
}

} // namespace

class TestAudioOutput : public QObject {
    Q_OBJECT
private slots:
    /// One tone cut into two files has to come out whole.
    void addsNothingBetweenTracks()
    {
        QTemporaryDir dir;
        // Lengths that do not fit any buffer size. The first is too long to be
        // taken in whole while paused.
        constexpr int firstLength = 400'001;
        constexpr int total = firstLength + 300'007;
        const QUrl first = writeWav(dir.filePath(QStringLiteral("1.wav")), tone(0, firstLength));
        const QUrl second = writeWav(dir.filePath(QStringLiteral("2.wav")), tone(firstLength, total - firstLength));

        const QString captured = dir.filePath(QStringLiteral("captured.raw"));
        {
            MpvPlaybackEngine engine(capturingMpv(captured));
            QSignalSpy finished(&engine, &IPlaybackEngine::finished);
            QSignalSpy advanced(&engine, &IPlaybackEngine::advanced);
            // This output is faster than real time, so choose before playing.
            engine.load(first, {.startPaused = true});
            QTRY_COMPARE(engine.state(), PlaybackState::Paused);
            engine.setNext(second);
            engine.play();
            QTRY_COMPARE(finished.count(), 1);
            QCOMPARE(advanced.count(), 1);
        }

        const QList<qint16> output = readSamples(captured);
        const QList<qint16> expected = tone(0, total);
        QCOMPARE(output.size(), expected.size());
        int worst = 0;
        for (qsizetype i = 0; i < output.size(); ++i)
            worst = std::max(worst, std::abs(output.at(i) - expected.at(i)));
        QVERIFY2(worst <= 2, qPrintable(QStringLiteral("Off by up to %1").arg(worst)));
    }

    /// Plays a tone through the equalizer and returns how much it changed.
    static double changeDb(double frequency, const EqualizerGains &gains, int rate = kRate)
    {
        QTemporaryDir dir;
        const QList<qint16> original = tone(0, rate * 4, frequency, rate);
        const QString captured = dir.filePath(QStringLiteral("captured.raw"));
        {
            MpvPlaybackEngine engine(capturingMpv(captured));
            QSignalSpy finished(&engine, &IPlaybackEngine::finished);
            engine.setEqualizer(gains);
            engine.load(writeWav(dir.filePath(QStringLiteral("tone.wav")), original, rate));
            [&] { QTRY_COMPARE(finished.count(), 1); }();
        }
        const auto level = [](const QList<qint16> &samples) {
            double sum = 0;
            for (const qint16 sample : samples)
                sum += double(sample) * sample;
            return samples.isEmpty() ? 0 : std::sqrt(sum / double(samples.size()));
        };
        return 20 * std::log10(level(readSamples(captured)) / level(original));
    }

    void equalizes()
    {
        const auto isAbout = [](double actual, double expected) { return std::abs(actual - expected) < 0.3; };
        EqualizerGains gains{};
        gains[5] = -12; // 1 kHz
        QVERIFY(isAbout(changeDb(1000, gains), -12));
        QVERIFY(isAbout(changeDb(62, gains), 0));
        // A raised band stays where it is and the others get quieter.
        gains[5] = 9;
        QVERIFY(isAbout(changeDb(1000, gains), 0));
        QVERIFY(isAbout(changeDb(62, gains), -9));
        // Files with a low sample rate lack the highest bands.
        QVERIFY(isAbout(changeDb(1000, gains, 8000), 0));
    }

    /// Moving the bands while music plays must not click or lose anything.
    void equalizesSmoothlyWhilePlaying()
    {
        QTemporaryDir dir;
        const QString captured = dir.filePath(QStringLiteral("captured.raw"));
        constexpr int firstLength = 20'000'001;
        constexpr int total = firstLength + 300'007;
        {
            MpvPlaybackEngine engine(capturingMpv(captured));
            QSignalSpy advanced(&engine, &IPlaybackEngine::advanced);
            QSignalSpy finished(&engine, &IPlaybackEngine::finished);
            engine.load(writeWav(dir.filePath(QStringLiteral("1.wav")), tone(0, firstLength)), {.startPaused = true});
            QTRY_COMPARE(engine.state(), PlaybackState::Paused);
            engine.setNext(writeWav(dir.filePath(QStringLiteral("2.wav")), tone(firstLength, total - firstLength)));
            engine.play();
            for (int i = 1; i <= 20 && advanced.isEmpty(); ++i) {
                EqualizerGains gains{};
                gains[4] = -0.5 * i; // 500 Hz, close to the tone
                engine.setEqualizer(gains);
                QTest::qWait(1);
            }
            QVERIFY(advanced.isEmpty()); // Otherwise the file is too short.
            QTRY_COMPARE(finished.count(), 1);
            QCOMPARE(advanced.count(), 1);
        }
        const QList<qint16> output = readSamples(captured);
        QCOMPARE(output.size(), total);
        const auto loudest = [&](qsizetype from) {
            return *std::max_element(output.cbegin() + from, output.cbegin() + from + 1000);
        };
        QVERIFY(loudest(0) > 11'900);
        QVERIFY(loudest(firstLength - 5000) < 5'000);
        // A smooth tone bends little from one sample to the next.
        int sharpest = 0;
        for (qsizetype i = 1; i < firstLength - 1; ++i)
            sharpest = std::max(sharpest, std::abs(output.at(i + 1) - 2 * output.at(i) + output.at(i - 1)));
        QVERIFY2(sharpest < 150, qPrintable(QString::number(sharpest)));
    }

    /// The fixture asks for -2.4 dB.
    void appliesReplayGain()
    {
        QTemporaryDir dir;
        const auto loudness = [&](LoudnessMode mode) {
            const QString captured = dir.filePath(QString::number(int(mode)));
            {
                MpvPlaybackEngine engine(capturingMpv(captured));
                QSignalSpy finished(&engine, &IPlaybackEngine::finished);
                engine.setLoudnessMode(mode);
                engine.load(QUrl::fromLocalFile(QStringLiteral(TEMPEST_FIXTURES "/Music/sample.flac")));
                [&] { QTRY_COMPARE(finished.count(), 1); }();
            }
            double sum = 0;
            for (const qint16 sample : readSamples(captured))
                sum += double(sample) * sample;
            return std::sqrt(sum);
        };
        const double original = loudness(LoudnessMode::Off);
        QVERIFY(original > 0);
        const double changeDb = 20 * std::log10(loudness(LoudnessMode::Track) / original);
        QVERIFY2(std::abs(changeDb + 2.4) < 0.1, qPrintable(QStringLiteral("%1 dB").arg(changeDb)));
    }
};

QTEST_GUILESS_MAIN(TestAudioOutput)
#include "tst_audiooutput.moc"
