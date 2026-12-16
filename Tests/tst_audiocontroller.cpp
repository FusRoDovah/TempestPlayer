#include "Controllers/AudioController.h"
#include "JsonSettingsStore.h"
#include "Support/FakePlaybackEngine.h"

#include <QTest>

using namespace tempest;

class TestAudioController : public QObject {
    Q_OBJECT

    const AudioDevice m_speakers{QStringLiteral("s"), QStringLiteral("Speakers")};
    const AudioDevice m_headset{QStringLiteral("h"), QStringLiteral("Headset")};

    static QStringList texts(const QVariantList &choices)
    {
        QStringList texts;
        for (const QVariant &choice : choices)
            texts << choice.toMap().value(QStringLiteral("text")).toString();
        return texts;
    }

private slots:
    void returnsToTheChosenDevice()
    {
        FakePlaybackEngine engine;
        JsonSettingsStore settings{QString()};
        {
            AudioController audio(engine, settings);
            engine.setAudioDevices({m_speakers, m_headset});
            audio.setDevice(m_headset.id);
            QCOMPARE(engine.audioDevice(), m_headset.id);
            engine.setAudioDevices({m_speakers});
            QCOMPARE(engine.audioDevice(), QString());
            QCOMPARE(audio.device(), m_headset.id);
            QCOMPARE(texts(audio.devices()).join(u'|'),
                     QStringLiteral("Windows Default|Speakers|Headset (not connected)"));
            engine.setAudioDevices({m_speakers, m_headset});
            QCOMPARE(engine.audioDevice(), m_headset.id);
            QCOMPARE(audio.devices().size(), 3);
        }
        // After a restart the devices become known a little later.
        FakePlaybackEngine restarted;
        AudioController audio(restarted, settings);
        QCOMPARE(restarted.audioDevice(), QString());
        restarted.setAudioDevices({m_headset});
        QCOMPARE(restarted.audioDevice(), m_headset.id);
        audio.setDevice({});
        QCOMPARE(restarted.audioDevice(), QString());
    }

    void remembersTheEqualizer()
    {
        FakePlaybackEngine engine;
        JsonSettingsStore settings{QString()};
        {
            AudioController audio(engine, settings);
            QCOMPARE(audio.profile(), QStringLiteral("flat"));
            QCOMPARE(engine.equalizer(), EqualizerGains{});
            audio.setProfile(QStringLiteral("bass"));
            const EqualizerGains bass = engine.equalizer();
            QVERIFY(bass[0] > 0);
            audio.setProfile(QStringLiteral("no such profile"));
            QCOMPARE(audio.profile(), QStringLiteral("bass"));

            // Changing a band starts from the profile that is active.
            audio.setGain(9, 99);
            QCOMPARE(audio.profile(), QStringLiteral("custom"));
            QCOMPARE(engine.equalizer()[0], bass[0]);
            QCOMPARE(engine.equalizer()[9], kEqualizerLimitDb);
            audio.setGain(10, 1); // No such band.
        }
        FakePlaybackEngine restarted;
        AudioController audio(restarted, settings);
        QCOMPARE(audio.profile(), QStringLiteral("custom"));
        const EqualizerGains custom = restarted.equalizer();
        QCOMPARE(custom, engine.equalizer());
        audio.setProfile(QStringLiteral("flat"));
        QCOMPARE(restarted.equalizer(), EqualizerGains{});
        audio.setProfile(QStringLiteral("custom")); // Still there.
        QCOMPARE(restarted.equalizer(), custom);
    }
};

QTEST_GUILESS_MAIN(TestAudioController)
#include "tst_audiocontroller.moc"
