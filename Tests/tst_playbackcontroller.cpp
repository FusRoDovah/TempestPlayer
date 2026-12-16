#include "Controllers/PlaybackController.h"
#include "Support/FakePlaybackEngine.h"

#include <QHash>
#include <QTest>

using namespace tempest;

namespace {

class MemorySettings final : public ISettingsStore {
public:
    QJsonValue value(const QString &key, const QJsonValue &fallback) const override
    {
        return values.value(key, fallback);
    }
    void setValue(const QString &key, const QJsonValue &value) override { values.insert(key, value); }
    void remove(const QString &key) override { values.remove(key); }
    bool save() override { return true; }

    QHash<QString, QJsonValue> values;
};

QUrl existingFile()
{
    return QUrl::fromLocalFile(QCoreApplication::applicationFilePath());
}

} // namespace

class TestPlaybackController : public QObject {
    Q_OBJECT
private slots:
    void opensTogglesAndReplays()
    {
        FakePlaybackEngine engine;
        MemorySettings settings;
        PlaybackController controller(engine, settings);
        controller.togglePlay(); // Nothing opened yet: no effect.
        QVERIFY(!controller.hasMedia());

        controller.open(existingFile());
        QCOMPARE(controller.title(), QStringLiteral("tst_playbackcontroller"));
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);
        controller.togglePlay();
        QVERIFY(!controller.isPlaying());
        controller.togglePlay();
        QVERIFY(controller.isPlaying());

        engine.advance(60'000);
        QCOMPARE(engine.state(), PlaybackState::Stopped);
        QVERIFY(controller.hasMedia());
        controller.togglePlay();
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);
    }

    void playsTracksInOrder()
    {
        FakePlaybackEngine engine;
        MemorySettings settings;
        PlaybackController controller(engine, settings);
        int finished = 0;
        connect(&controller, &PlaybackController::finished, this, [&] { ++finished; });
        const QString path = QCoreApplication::applicationFilePath();
        const QList<TrackItem> tracks{
            {.id = QStringLiteral("a"), .title = QStringLiteral("A"), .artist = QStringLiteral("Rimuru"), .path = path},
            {.id = QStringLiteral("b"), .title = QStringLiteral("B"), .path = path},
            {.id = QStringLiteral("c"), .title = QStringLiteral("C"), .path = path},
        };
        controller.playTracks(tracks, 7); // Out of range: no effect.
        QVERIFY(!controller.hasMedia());

        controller.playTracks(tracks, 0);
        QCOMPARE(controller.artist(), QStringLiteral("Rimuru"));
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);
        engine.advance(60'000);
        QCOMPARE(controller.trackId(), QStringLiteral("b"));
        QCOMPARE(finished, 0);
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);

        engine.advance(5000);
        controller.previous(); // Starts over first, then goes back.
        QCOMPARE(controller.trackId(), QStringLiteral("b"));
        QCOMPARE(engine.positionMs(), 0);
        controller.previous();
        QCOMPARE(controller.trackId(), QStringLiteral("a"));
        controller.next();
        controller.next();
        QCOMPARE(controller.trackId(), QStringLiteral("c"));
        QVERIFY(!controller.hasNext());
        controller.next();
        QCOMPARE(controller.trackId(), QStringLiteral("c"));
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);
        engine.advance(60'000);
        QCOMPARE(finished, 1);

        controller.playTracks(tracks, 0);
        controller.open(existingFile()); // A single file replaces the list.
        QVERIFY(!controller.hasNext());
        QVERIFY(controller.trackId().isEmpty());
    }

    void repeatsAndEditsTheQueue()
    {
        FakePlaybackEngine engine;
        MemorySettings settings;
        PlaybackController controller(engine, settings);
        const QString path = QCoreApplication::applicationFilePath();
        const QList<TrackItem> tracks{{.id = QStringLiteral("a"), .path = path}, {.id = QStringLiteral("b"), .path = path}};
        controller.enqueue(tracks, false); // Nothing open yet: plays.
        QCOMPARE(controller.trackId(), QStringLiteral("a"));
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);

        controller.setRepeat(PlaybackController::RepeatOne);
        engine.advance(60'000);
        QCOMPARE(controller.trackId(), QStringLiteral("a"));
        controller.next(); // Only the end of a track repeats it.
        QCOMPARE(controller.trackId(), QStringLiteral("b"));
        QVERIFY(!controller.hasNext());
        controller.setRepeat(PlaybackController::RepeatAll);
        QVERIFY(controller.hasNext());
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);
        engine.advance(60'000);
        QCOMPARE(controller.trackId(), QStringLiteral("a"));
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);

        controller.enqueue({{.id = QStringLiteral("c"), .path = path}}, true);
        controller.removeFromQueue(0);
        QCOMPARE(controller.trackId(), QStringLiteral("c"));
        controller.removeFromQueue(1); // Not the current one.
        QCOMPARE(controller.trackId(), QStringLiteral("c"));
        controller.removeFromQueue(0); // The last one.
        QCOMPARE(engine.state(), PlaybackState::Stopped);
        QVERIFY(!controller.hasMedia());

        controller.playTracks(tracks, 0);
        controller.clearQueue(); // Plays on.
        QCOMPARE(controller.trackId(), QStringLiteral("a"));
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);

        controller.setShuffle(true);
        PlaybackController restarted(engine, settings);
        QVERIFY(restarted.shuffle());
        QCOMPARE(restarted.repeat(), PlaybackController::RepeatAll);
    }

    void seeksRelatively()
    {
        FakePlaybackEngine engine;
        MemorySettings settings;
        PlaybackController controller(engine, settings);
        controller.open(existingFile());
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);
        controller.seek(5000);
        controller.seekBy(-1000);
        QCOMPARE(controller.position(), 4000);
    }

    void remembersVolumeButNotMute()
    {
        FakePlaybackEngine engine;
        MemorySettings settings;
        {
            PlaybackController controller(engine, settings);
            controller.setVolume(0.4);
            controller.setMuted(true);
            QCOMPARE(engine.volume(), 0.0);
            QCOMPARE(controller.volume(), 0.4);
            controller.setMuted(false);
            QCOMPARE(engine.volume(), 0.4);
            controller.setMuted(true);
        }
        PlaybackController next(engine, settings);
        QVERIFY(!next.isMuted());
        QCOMPARE(engine.volume(), 0.4);
    }

    void explainsErrorsAndClearsThem()
    {
        FakePlaybackEngine engine;
        MemorySettings settings;
        PlaybackController controller(engine, settings);
        controller.open(QUrl::fromLocalFile(QStringLiteral("C:/nope.mkv")));
        QTRY_VERIFY(!controller.errorText().isEmpty());
        controller.open(existingFile());
        QVERIFY(controller.errorText().isEmpty());
    }

    void titleHidesUrlQuery()
    {
        FakePlaybackEngine engine;
        MemorySettings settings;
        PlaybackController controller(engine, settings);
        controller.open(QUrl(QStringLiteral("https://example.org/a/show.mp4?token=SECRET")));
        QCOMPARE(controller.title(), QStringLiteral("show.mp4"));
    }
};

QTEST_GUILESS_MAIN(TestPlaybackController)
#include "tst_playbackcontroller.moc"
