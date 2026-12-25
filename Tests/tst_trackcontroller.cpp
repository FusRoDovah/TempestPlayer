#include "Controllers/ChapterController.h"
#include "Controllers/PictureController.h"
#include "Controllers/PlaybackController.h"
#include "Controllers/TrackController.h"
#include "JsonSettingsStore.h"
#include "Services/DisplayKeeper.h"
#include "Support/FakePlaybackEngine.h"

#include <QSignalSpy>
#include <QTemporaryDir>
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
        QSignalSpy language(&tracks, &TrackController::audioLanguageChosen);
        engine.setTracks({{.kind = TrackKind::Audio, .id = 1, .language = QStringLiteral("und")},
                          {.kind = TrackKind::Audio, .id = 2, .title = QStringLiteral("Dub"), .language = QStringLiteral("eng"), .selected = true},
                          {.kind = TrackKind::Subtitle, .id = 1, .title = QStringLiteral("Signs")}});
        tracks.setAudioTrack(2);
        tracks.setAudioTrack(1); // Says nothing about its language.
        QCOMPARE(language.count(), 1);
        QCOMPARE(language.constFirst().constFirst().toString(), QStringLiteral("eng"));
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

    void findsChapters()
    {
        QCOMPARE(chaptersFromDescription(QStringLiteral("0:00 Start\n1:05 - Middle\nLast part 1:02:03")),
                 (QList<Chapter>{{QStringLiteral("Start"), 0}, {QStringLiteral("Middle"), 65'000},
                                 {QStringLiteral("Last part"), 3'723'000}}));
        QVERIFY(chaptersFromDescription(QStringLiteral("0:00 a\n1:00 b")).isEmpty()); // Too few.
        QVERIFY(chaptersFromDescription(QStringLiteral("0:10 a\n1:00 b\n2:00 c")).isEmpty()); // Not from the start.
        QVERIFY(chaptersFromDescription(QStringLiteral("0:00 a\n2:00 b\n1:00 c")).isEmpty()); // Out of order.

        // yt-dlp's file next to a download, used when the video has none.
        QTemporaryDir dir;
        const QString video = dir.filePath(QStringLiteral("Talk [abc].mkv"));
        QVERIFY(QFile(video).open(QIODevice::WriteOnly));
        QFile info(dir.filePath(QStringLiteral("Talk [abc].info.json")));
        QVERIFY(info.open(QIODevice::WriteOnly));
        info.write(R"({"title":"Talk","chapters":[{"start_time":0.0,"title":"Hello"},{"start_time":4.5,"title":"Questions"}]})");
        info.close();

        FakePlaybackEngine engine;
        JsonSettingsStore settings{QString()};
        PlaybackController player(engine, settings);
        ChapterController chapters(engine, player);
        player.open(QUrl::fromLocalFile(video));
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);
        QCOMPARE(chapters.chapters().size(), 2);
        QCOMPARE(chapters.currentTitle(), QStringLiteral("Hello"));
        QCOMPARE(chapters.next(), QStringLiteral("Questions"));
        QCOMPARE(player.position(), 4'500);
        QCOMPARE(chapters.next(), QString()); // The last one.
        for (int i = 0; i < 4; ++i)
            engine.advance(1000);
        QCOMPARE(chapters.previous(), QStringLiteral("Questions")); // Back to its start.
        QCOMPARE(chapters.previous(), QStringLiteral("Hello"));

        // The file's own chapters come first.
        engine.setChapters({{QStringLiteral("One"), 0}, {QStringLiteral(""), 3000}});
        QCOMPARE(chapters.chapterList().at(1).toMap().value(QStringLiteral("text")).toString(), QStringLiteral("Chapter 2"));
        player.open(QUrl::fromLocalFile(dir.filePath(QStringLiteral("other.mkv"))));
        engine.setChapters({});
        QVERIFY(chapters.chapters().isEmpty());
        QCOMPARE(chapters.current(), -1);
    }

    void namesScreenshots()
    {
        QCOMPARE(screenshotName(QStringLiteral(" What? A/B: \"C\" ... "), 3'723'045), QStringLiteral("What A B C 01-02-03.045"));
        QCOMPARE(screenshotName(QStringLiteral("..."), 0), QStringLiteral("Video 00-00-00.000"));
        QVERIFY(screenshotName(QString(500, u'a'), 0).size() < 150);
    }

    void shapesPictures()
    {
        FakePlaybackEngine engine;
        JsonSettingsStore settings{QString()};
        PlaybackController player(engine, settings);
        QTemporaryDir folder;
        PictureController picture(engine, player, settings, folder.filePath(QStringLiteral("new")));
        const QUrl place = QUrl::fromLocalFile(folder.filePath(QStringLiteral("a/")));
        player.open(place.resolved(QUrl(QStringLiteral("1.mkv"))));
        QCOMPARE(picture.nextAspect(), QStringLiteral("16:9"));
        QCOMPARE(picture.nextCrop(), QStringLiteral("Fill"));
        QVERIFY(engine.pictureShape().fill);
        QCOMPARE(engine.pictureShape().aspect, 16.0 / 9);
        player.open(place.resolved(QUrl(QStringLiteral("2.mkv")))); // The next episode.
        QVERIFY(picture.isChanged());
        for (qsizetype i = 1; i < picture.crops().size(); ++i)
            picture.nextCrop();
        QCOMPARE(picture.crop(), 0);
        player.open(m_file);
        QVERIFY(!picture.isChanged());
        QCOMPARE(engine.pictureShape(), PictureShape{});

        QSignalSpy taken(&picture, &PictureController::screenshotTaken);
        picture.takeScreenshot(); // The fake engine cannot.
        QCOMPARE(taken.constFirst().constFirst().toString(), QString());
        QVERIFY(picture.screenshotFolder().isLocalFile());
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
