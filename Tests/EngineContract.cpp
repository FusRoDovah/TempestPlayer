// The behaviour every IPlaybackEngine must have. Built once per engine.

#include "EngineContract.h"

#include <QDataStream>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace tempest;

class EngineContract : public QObject {
    Q_OBJECT

    QTemporaryDir m_dir;
    QUrl m_tone;

private slots:
    void initTestCase()
    {
        // Ten seconds of silence, under a name that is not ASCII.
        const QString path = m_dir.filePath(QStringLiteral("静か.wav"));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        constexpr quint32 rate = 8000;
        constexpr quint32 bytes = rate * 2 * 10;
        QDataStream out(&file);
        out.setByteOrder(QDataStream::LittleEndian);
        out.writeRawData("RIFF", 4);
        out << quint32(36 + bytes);
        out.writeRawData("WAVEfmt ", 8);
        out << quint32(16) << quint16(1) << quint16(1) << rate << quint32(rate * 2) << quint16(2) << quint16(16);
        out.writeRawData("data", 4);
        out << bytes;
        const QByteArray silence(bytes, '\0');
        out.writeRawData(silence.constData(), int(silence.size()));
        m_tone = QUrl::fromLocalFile(path);
    }

    void playsPausesAndStops()
    {
        const auto engine = makeEngine();
        engine->load(m_tone);
        QCOMPARE(engine->state(), PlaybackState::Loading);
        QTRY_COMPARE(engine->state(), PlaybackState::Playing);
        QTRY_COMPARE(engine->durationMs(), 10'000);
        QVERIFY(!engine->hasVideo());
        QTRY_VERIFY(engine->positionMs() > 200);
        engine->pause();
        QTRY_COMPARE(engine->state(), PlaybackState::Paused);
        engine->play();
        QTRY_COMPARE(engine->state(), PlaybackState::Playing);
        engine->stop();
        QTRY_COMPARE(engine->state(), PlaybackState::Stopped);
        QCOMPARE(engine->positionMs(), 0);
        QCOMPARE(engine->durationMs(), -1);
    }

    void startsPausedAtAPosition()
    {
        const auto engine = makeEngine();
        engine->load(m_tone, {.startMs = 4000, .startPaused = true});
        QTRY_COMPARE(engine->state(), PlaybackState::Paused);
        QTRY_VERIFY(qAbs(engine->positionMs() - 4000) < 50);
    }

    void reportsMissingFiles()
    {
        const auto engine = makeEngine();
        QSignalSpy errors(engine.get(), &IPlaybackEngine::errorOccurred);
        engine->load(QUrl::fromLocalFile(m_dir.filePath(QStringLiteral("missing.flac"))));
        QTRY_COMPARE(errors.count(), 1);
        QCOMPARE(engine->state(), PlaybackState::Failed);
        QCOMPARE(errors.at(0).at(0).value<PlaybackError>().kind, PlaybackErrorKind::NotFound);
        engine->load(m_tone);
        QTRY_COMPARE(engine->state(), PlaybackState::Playing);
    }

    void stopCancelsLoading()
    {
        const auto engine = makeEngine();
        engine->load(m_tone);
        engine->stop();
        QTest::qWait(300);
        QCOMPARE(engine->state(), PlaybackState::Stopped);
        QCOMPARE(engine->durationMs(), -1);
    }

    void newFileReplacesTheOldOneQuietly()
    {
        const auto engine = makeEngine();
        QSignalSpy errors(engine.get(), &IPlaybackEngine::errorOccurred);
        QSignalSpy finished(engine.get(), &IPlaybackEngine::finished);
        for (int i = 0; i < 5; ++i)
            engine->load(m_tone, {.startMs = i * 1000});
        QTRY_COMPARE(engine->state(), PlaybackState::Playing);
        QTRY_VERIFY(engine->positionMs() >= 4000);
        QCOMPARE(errors.count(), 0);
        QCOMPARE(finished.count(), 0);
    }

    void clampsValues()
    {
        const auto engine = makeEngine();
        engine->seek(500);
        QCOMPARE(engine->positionMs(), 0); // Nothing is loaded yet.
        engine->load(m_tone, {.startPaused = true});
        QTRY_COMPARE(engine->state(), PlaybackState::Paused);
        QTRY_VERIFY(engine->durationMs() > 0);
        engine->seek(-5);
        QCOMPARE(engine->positionMs(), 0);
        engine->seek(3000);
        QCOMPARE(engine->positionMs(), 3000);
        engine->setVolume(3);
        QCOMPARE(engine->volume(), 1.0);
        engine->setSpeed(100);
        QCOMPARE(engine->speed(), 4.0);
    }

    void continuesWithTheNextItem()
    {
        const auto engine = makeEngine();
        QSignalSpy advanced(engine.get(), &IPlaybackEngine::advanced);
        QSignalSpy finished(engine.get(), &IPlaybackEngine::finished);
        QSignalSpy states(engine.get(), &IPlaybackEngine::stateChanged);
        engine->load(m_tone, {.startMs = 9000});
        QTRY_COMPARE(engine->state(), PlaybackState::Playing);
        engine->setNext(QUrl::fromLocalFile(m_dir.filePath(QStringLiteral("missing.flac"))));
        engine->setNext(m_tone); // Replaces the earlier choice.
        states.clear();
        QTRY_COMPARE(advanced.count(), 1);
        QCOMPARE(finished.count(), 0);
        QVERIFY(engine->positionMs() < 1000);
        QTRY_COMPARE(engine->durationMs(), 10'000);
        QTRY_VERIFY(engine->positionMs() > 200);
        QCOMPARE(engine->state(), PlaybackState::Playing);
        QCOMPARE(states.count(), 0);

        // Nothing was named for after this one.
        engine->seek(9500);
        QTRY_COMPARE(finished.count(), 1);
        QCOMPARE(advanced.count(), 1);
    }

    void forgetsTheNextItem()
    {
        const auto engine = makeEngine();
        QSignalSpy advanced(engine.get(), &IPlaybackEngine::advanced);
        QSignalSpy finished(engine.get(), &IPlaybackEngine::finished);
        engine->load(m_tone, {.startMs = 9000});
        QTRY_COMPARE(engine->state(), PlaybackState::Playing);
        engine->setNext(m_tone);
        engine->setNext({});
        QTRY_COMPARE(finished.count(), 1);

        engine->load(m_tone);
        engine->setNext(m_tone);
        engine->load(m_tone, {.startMs = 9500}); // Forgets it as well.
        QTRY_COMPARE(finished.count(), 2);
        QTest::qWait(300);
        QCOMPARE(engine->state(), PlaybackState::Stopped);
        QCOMPARE(advanced.count(), 0);
    }

    void finishesOnceAtTheEnd()
    {
        const auto engine = makeEngine();
        QSignalSpy finished(engine.get(), &IPlaybackEngine::finished);
        engine->load(m_tone, {.startMs = 9500});
        QTRY_COMPARE(finished.count(), 1);
        QCOMPARE(engine->state(), PlaybackState::Stopped);
        QTest::qWait(200);
        QCOMPARE(finished.count(), 1);
    }
};

QTEST_GUILESS_MAIN(EngineContract)
#include "EngineContract.moc"
