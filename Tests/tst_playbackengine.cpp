#include "Support/FakePlaybackEngine.h"

#include <QCoreApplication>
#include <QSignalSpy>
#include <QTest>

using namespace tempest;

// Checks the IPlaybackEngine contract. The libmpv engine will run the same
// expectations in Phase 2.
class TestPlaybackEngine : public QObject {
    Q_OBJECT

    static QUrl existingFile() { return QUrl::fromLocalFile(QCoreApplication::applicationFilePath()); }

private slots:
    void loadsThenPlaysPausesAndStops()
    {
        FakePlaybackEngine engine;
        engine.load(existingFile());
        QCOMPARE(engine.state(), PlaybackState::Loading);
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);
        QVERIFY(engine.durationMs() > 0);
        engine.pause();
        QTRY_COMPARE(engine.state(), PlaybackState::Paused);
        engine.play();
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);
        engine.stop();
        QTRY_COMPARE(engine.state(), PlaybackState::Stopped);
        QCOMPARE(engine.durationMs(), -1);
    }

    void startsPausedAtAPosition()
    {
        FakePlaybackEngine engine;
        engine.load(existingFile(), {.startMs = 4000, .startPaused = true});
        QTRY_COMPARE(engine.state(), PlaybackState::Paused);
        QCOMPARE(engine.positionMs(), 4000);
    }

    void reportsMissingFiles()
    {
        FakePlaybackEngine engine;
        QSignalSpy errors(&engine, &IPlaybackEngine::errorOccurred);
        engine.load(QUrl::fromLocalFile(QStringLiteral("C:/does/not/exist.flac")));
        QTRY_COMPARE(errors.count(), 1);
        QCOMPARE(engine.state(), PlaybackState::Failed);
        QCOMPARE(errors.at(0).at(0).value<PlaybackError>().kind, PlaybackErrorKind::NotFound);
    }

    void stopCancelsLoading()
    {
        FakePlaybackEngine engine;
        engine.load(existingFile());
        engine.stop();
        QCoreApplication::processEvents();
        QCOMPARE(engine.state(), PlaybackState::Stopped);
    }

    void clampsSeekVolumeAndSpeed()
    {
        FakePlaybackEngine engine;
        engine.seek(500);
        QCOMPARE(engine.positionMs(), 0); // Nothing is loaded yet.
        engine.load(existingFile(), {.startPaused = true});
        QTRY_COMPARE(engine.state(), PlaybackState::Paused);
        engine.seek(-5);
        QCOMPARE(engine.positionMs(), 0);
        engine.seek(engine.durationMs() + 1);
        QCOMPARE(engine.positionMs(), engine.durationMs());
        engine.setVolume(3);
        QCOMPARE(engine.volume(), 1.0);
        engine.setSpeed(100);
        QCOMPARE(engine.speed(), 4.0);
    }

    void finishesOnceAtTheEnd()
    {
        FakePlaybackEngine engine;
        QSignalSpy finished(&engine, &IPlaybackEngine::finished);
        engine.load(existingFile());
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);
        engine.setSpeed(2.0);
        engine.advance(1000);
        QCOMPARE(engine.positionMs(), 2000);
        engine.advance(60'000);
        engine.advance(60'000);
        QCOMPARE(finished.count(), 1);
        QCOMPARE(engine.state(), PlaybackState::Stopped);
    }
};

QTEST_GUILESS_MAIN(TestPlaybackEngine)
#include "tst_playbackengine.moc"
