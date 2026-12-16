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
