#include "Controllers/PlaybackController.h"
#include "Support/FakePlaybackEngine.h"

#include <QHash>
#include <QTemporaryDir>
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
    void takesOverNewTags()
    {
        FakePlaybackEngine engine;
        MemorySettings settings;
        PlaybackController controller(engine, settings);
        TrackItem one{.id = QStringLiteral("1"), .title = QStringLiteral("Old"), .path = existingFile().toLocalFile()};
        TrackItem two = one;
        two.id = QStringLiteral("2");
        controller.playTracks({one, two}, 0);
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);
        int media = 0;
        int details = 0;
        connect(&controller, &PlaybackController::mediaChanged, this, [&] { ++media; });
        connect(&controller, &PlaybackController::detailsChanged, this, [&] { ++details; });
        controller.updateDetails({one});
        QCOMPARE(details, 0);
        one.title = QStringLiteral("New");
        controller.updateDetails({one});
        QCOMPARE(controller.title(), QStringLiteral("New"));
        QCOMPARE(controller.queue()->items().at(0).title, QStringLiteral("New"));
        QCOMPARE(controller.queue()->items().at(1).title, QStringLiteral("Old"));
        QCOMPARE(details, 1);
        QCOMPARE(media, 0); // It is not another item.
        QCOMPARE(engine.state(), PlaybackState::Playing);
    }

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

    void tellsTheEngineWhatFollows()
    {
        FakePlaybackEngine engine;
        MemorySettings settings;
        PlaybackController controller(engine, settings);
        QTemporaryDir dir;
        QList<TrackItem> tracks;
        for (const QString &name : {QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")}) {
            QFile file(dir.filePath(name));
            QVERIFY(file.open(QIODevice::WriteOnly));
            tracks.append({.id = name, .title = name.toUpper(), .path = file.fileName()});
        }
        const auto urlOf = [&](int i) { return std::optional(QUrl::fromLocalFile(tracks.at(i).path)); };
        QStringList started;
        connect(&controller, &PlaybackController::mediaChanged, this, [&] { started << controller.trackId(); });

        controller.playTracks(tracks, 0);
        QCOMPARE(engine.next(), urlOf(1));
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);
        controller.moveInQueue(2, 1);
        QCOMPARE(engine.next(), urlOf(2));
        controller.setRepeat(PlaybackController::RepeatOne);
        QCOMPARE(engine.next(), urlOf(0));
        controller.setRepeat(PlaybackController::RepeatOff);
        QCOMPARE(engine.next(), urlOf(2));

        engine.advance(60'000); // Goes on by itself, without loading.
        QCOMPARE(engine.state(), PlaybackState::Playing);
        QCOMPARE(controller.title(), QStringLiteral("C"));
        QCOMPARE(controller.queue()->currentIndex(), 1);
        QCOMPARE(engine.next(), urlOf(1));
        controller.removeFromQueue(2);
        QVERIFY(!engine.next());
        controller.setRepeat(PlaybackController::RepeatAll);
        QCOMPARE(engine.next(), urlOf(0));
        controller.setRepeat(PlaybackController::RepeatOne);
        engine.advance(60'000); // Each repetition counts as a new play.
        engine.advance(60'000);
        QCOMPARE(started, QStringLiteral("a c c c").split(u' '));
        QCOMPARE(controller.queue()->currentIndex(), 1);
        controller.clearQueue();
        QVERIFY(!engine.next());
    }

    void evensOutLoudness()
    {
        FakePlaybackEngine engine;
        MemorySettings settings;
        const QString path = QCoreApplication::applicationFilePath();
        {
            PlaybackController controller(engine, settings);
            controller.playTracks({{.id = QStringLiteral("a"), .path = path, .trackGain = -2.4, .albumGain = -5},
                                   {.id = QStringLiteral("b"), .path = path, .trackGain = 1.5},
                                   {.id = QStringLiteral("c"), .path = path}}, 0);
            QVERIFY(!controller.gain().isValid());
            QCOMPARE(engine.loudnessMode(), LoudnessMode::Off);
            controller.setLoudness(PlaybackController::LoudnessTrack);
            QCOMPARE(engine.loudnessMode(), LoudnessMode::Track);
            QCOMPARE(controller.gain().toDouble(), -2.4);
            controller.setLoudness(PlaybackController::LoudnessAlbum);
            QCOMPARE(controller.gain().toDouble(), -5.0);
            controller.next();
            QCOMPARE(controller.gain().toDouble(), 1.5);
            controller.next();
            QVERIFY(!controller.gain().isValid());
        }
        const PlaybackController restarted(engine, settings);
        QCOMPARE(restarted.loudness(), PlaybackController::LoudnessAlbum);
        QCOMPARE(engine.loudnessMode(), LoudnessMode::Album);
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
