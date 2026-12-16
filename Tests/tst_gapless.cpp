#include "MpvPlaybackEngine.h"

#include <QDataStream>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <cmath>
#include <numbers>

using namespace tempest;

namespace {

constexpr int kRate = 44100;

/// A tone whose phase depends only on the sample's number.
QList<qint16> tone(int first, int count)
{
    QList<qint16> samples(count);
    for (int i = 0; i < count; ++i)
        samples[i] = static_cast<qint16>(std::lround(12000 * std::sin(2 * std::numbers::pi * 441.7 * (first + i) / kRate)));
    return samples;
}

QUrl writeWav(const QString &path, const QList<qint16> &samples)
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
    out << quint32(16) << quint16(1) << quint16(1) << quint32(kRate) << quint32(kRate * 2) << quint16(2) << quint16(16);
    out.writeRawData("data", 4);
    out << bytes;
    for (const qint16 sample : samples)
        out << sample;
    return QUrl::fromLocalFile(path);
}

} // namespace

class TestGapless : public QObject {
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
            const MpvHandle mpv = createMpv(MpvMode::Headless);
            mpv_set_property_string(mpv.get(), "ao", "pcm");
            mpv_set_property_string(mpv.get(), "ao-pcm-waveheader", "no");
            QCOMPARE(mpv_set_property_string(mpv.get(), "ao-pcm-file", captured.toUtf8().constData()), 0);
            MpvPlaybackEngine engine(mpv);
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

        QFile file(captured);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray bytes = file.readAll();
        QList<qint16> output(bytes.size() / 2);
        std::memcpy(output.data(), bytes.constData(), size_t(output.size()) * 2);
        const QList<qint16> expected = tone(0, total);
        QCOMPARE(output.size(), expected.size());
        int worst = 0;
        for (qsizetype i = 0; i < output.size(); ++i)
            worst = std::max(worst, std::abs(output.at(i) - expected.at(i)));
        QVERIFY2(worst <= 2, qPrintable(QStringLiteral("Off by up to %1").arg(worst)));
    }
};

QTEST_GUILESS_MAIN(TestGapless)
#include "tst_gapless.moc"
