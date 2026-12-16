#include "Controllers/PlaybackController.h"
#include "Controllers/TrackController.h"
#include "JsonSettingsStore.h"
#include "Services/DisplayKeeper.h"
#include "Support/FakePlaybackEngine.h"

#include <QSignalSpy>
#include <QTest>

using namespace tempest;

class TestTrackController : public QObject {
    Q_OBJECT

    const QUrl m_file = QUrl::fromLocalFile(QCoreApplication::applicationFilePath());

private slots:
    void namesTracks()
    {
        QCOMPARE(trackName({.id = 1, .language = QStringLiteral("jpn"), .codec = QStringLiteral("flac"), .channels = 6}),
                 QStringLiteral("Japanese [FLAC 5.1]"));
        QCOMPARE(trackName({.id = 2, .title = QStringLiteral("Signs"), .language = QStringLiteral("en"),
                            .codec = QStringLiteral("ass")}),
                 QStringLiteral("English · Signs [ASS]"));
        QCOMPARE(trackName({.id = 3, .title = QStringLiteral("english"), .language = QStringLiteral("eng"),
                            .codec = QStringLiteral("subrip")}),
                 QStringLiteral("English [SRT]"));
        QCOMPARE(trackName({.id = 5, .title = QStringLiteral("srt"), .codec = QStringLiteral("subrip")}),
                 QStringLiteral("Track 5 [SRT]"));
        QCOMPARE(trackName({.id = 4, .language = QStringLiteral("und")}), QStringLiteral("Track 4"));
    }

    void switchesTracksAndResetsDelays()
    {
        FakePlaybackEngine engine;
        JsonSettingsStore settings{QString()};
        PlaybackController player(engine, settings);
        TrackController tracks(engine, player);
        QSignalSpy rejected(&tracks, &TrackController::subtitlesRejected);
        player.open(m_file);
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);
        QCOMPARE(tracks.nextAudioTrack(), QString());
        engine.setTracks({{.kind = TrackKind::Audio, .id = 1, .selected = true},
                          {.kind = TrackKind::Audio, .id = 2, .title = QStringLiteral("Commentary")},
                          {.kind = TrackKind::Subtitle, .id = 1, .title = QStringLiteral("Signs")}});
        QCOMPARE(tracks.audioTrack(), 1);
        QCOMPARE(tracks.nextAudioTrack(), QStringLiteral("Commentary"));
        QCOMPARE(tracks.audioTrack(), 2);
        tracks.nextAudioTrack();
        QCOMPARE(tracks.audioTrack(), 1);
        QCOMPARE(tracks.subtitleTracks().size(), 2);
        QCOMPARE(tracks.nextSubtitleTrack(), QStringLiteral("Signs"));
        QCOMPARE(tracks.nextSubtitleTrack(), QStringLiteral("Off"));
        QCOMPARE(tracks.subtitleTrack(), 0);

        tracks.addSubtitles(m_file);
        QCOMPARE(tracks.subtitleTrack(), 2);
        tracks.addSubtitles(QUrl::fromLocalFile(QStringLiteral("C:/no such file.srt")));
        QCOMPARE(rejected.count(), 1);
        QVERIFY(TrackController::isSubtitleFile(QUrl::fromLocalFile(QStringLiteral("C:/a.ASS"))));
        QVERIFY(!TrackController::isSubtitleFile(QUrl::fromLocalFile(QStringLiteral("C:/a.mkv"))));

        tracks.setSubtitleDelay(-150);
        tracks.setAudioDelay(100);
        QCOMPARE(engine.delayMs(TrackKind::Subtitle), -150);
        QCOMPARE(engine.delayMs(TrackKind::Audio), 100);
        player.open(m_file);
        QCOMPARE(engine.delayMs(TrackKind::Subtitle), 0);
        QCOMPARE(tracks.audioDelay(), 0);
    }

    void keepsTheDisplayOnForPlayingVideosOnly()
    {
        FakePlaybackEngine engine;
        JsonSettingsStore settings{QString()};
        PlaybackController player(engine, settings);
        QList<bool> calls;
        {
            const DisplayKeeper keeper(player, [&](bool on) { calls << on; });
            player.open(m_file);
            QTRY_COMPARE(engine.state(), PlaybackState::Playing);
            QVERIFY(calls.isEmpty()); // Music.
            engine.setHasVideo(true);
            player.togglePlay();
            QCOMPARE(calls, QList<bool>({true, false}));
            player.togglePlay();
        }
        QCOMPARE(calls, QList<bool>({true, false, true, false}));
    }
};

QTEST_GUILESS_MAIN(TestTrackController)
#include "tst_trackcontroller.moc"
