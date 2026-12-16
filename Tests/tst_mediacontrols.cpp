#include "Controllers/PlaybackController.h"
#include "JsonSettingsStore.h"
#include "Services/MediaControlsLink.h"
#include "Support/FakePlaybackEngine.h"

#include <QTest>

using namespace tempest;

namespace {

class FakeMediaControls final : public IMediaControls {
public:
    void setItem(const Item &newItem) override { item = newItem; }
    void clear() override { item = {}; }
    void setState(PlaybackState newState) override { state = newState; }
    void setTimeline(qint64 position, qint64 duration) override
    {
        positionMs = position;
        durationMs = duration;
        ++timelines;
    }
    void setSpeed(double newSpeed) override { speed = newSpeed; }
    void setCanGoNext(bool can) override { canGoNext = can; }

    Item item;
    PlaybackState state = PlaybackState::Failed;
    qint64 positionMs = 0;
    qint64 durationMs = 0;
    int timelines = 0;
    double speed = 0;
    bool canGoNext = false;
};

} // namespace

class TestMediaControls : public QObject {
    Q_OBJECT
private slots:
    void followsThePlayerAndObeysKeys()
    {
        FakePlaybackEngine engine;
        JsonSettingsStore settings{QString()};
        PlaybackController player(engine, settings);
        FakeMediaControls controls;
        const MediaControlsLink link(player, controls, [](const QString &key) { return u"C:/art/" + key; });
        QCOMPARE(controls.state, PlaybackState::Stopped);
        QVERIFY(controls.item.title.isEmpty());

        const QString path = QCoreApplication::applicationFilePath();
        player.playTracks({{.id = QStringLiteral("a"), .title = QStringLiteral("A"), .artist = QStringLiteral("Rimuru"),
                            .album = QStringLiteral("Tempest"), .path = path, .artworkKey = QStringLiteral("k")},
                           {.id = QStringLiteral("b"), .title = QStringLiteral("B"), .path = path}}, 0);
        QTRY_COMPARE(controls.state, PlaybackState::Playing);
        QCOMPARE(controls.item.title, QStringLiteral("A"));
        QCOMPARE(controls.item.album, QStringLiteral("Tempest"));
        QCOMPARE(controls.item.artworkPath, QStringLiteral("C:/art/k"));
        QCOMPARE(controls.durationMs, 10'000);
        QVERIFY(controls.canGoNext);

        // Small steps are not reported one by one, jumps are.
        controls.timelines = 0;
        engine.advance(10);
        engine.advance(10);
        QCOMPARE(controls.timelines, 0);
        emit controls.seekRequested(7000);
        QCOMPARE(controls.positionMs, 7000);

        emit controls.playRequested(); // Already playing.
        QCOMPARE(controls.state, PlaybackState::Playing);
        emit controls.pauseRequested();
        emit controls.pauseRequested();
        QCOMPARE(controls.state, PlaybackState::Paused);
        emit controls.playRequested();
        QCOMPARE(controls.state, PlaybackState::Playing);

        emit controls.nextRequested();
        QTRY_COMPARE(controls.state, PlaybackState::Playing);
        QCOMPARE(controls.item.title, QStringLiteral("B"));
        QVERIFY(controls.item.artworkPath.isEmpty());
        QVERIFY(!controls.canGoNext);
        emit controls.previousRequested();
        QCOMPARE(controls.item.title, QStringLiteral("A"));
        emit controls.stopRequested();
        QCOMPARE(controls.state, PlaybackState::Stopped);
    }
};

QTEST_GUILESS_MAIN(TestMediaControls)
#include "tst_mediacontrols.moc"
