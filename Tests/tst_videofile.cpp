#include "MpvPlaybackEngine.h"
#include "VideoProbe.h"

#include <QImage>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace tempest;

namespace {

QUrl fixture(const char *name)
{
    return QUrl::fromLocalFile(QStringLiteral(TEMPEST_FIXTURES "/Video/") + QLatin1String(name));
}

int selected(const IPlaybackEngine &engine, TrackKind kind)
{
    const QList<MediaTrack> tracks = engine.tracks();
    for (const MediaTrack &track : tracks) {
        if (track.kind == kind && track.selected)
            return track.id;
    }
    return 0;
}

} // namespace

class TestVideoFile : public QObject {
    Q_OBJECT
private slots:
    void describesFiles()
    {
        VideoProbe probe;
        for (int i = 0; i < 2; ++i) {
            const std::optional<VideoMetadata> video = probe.readVideo(fixture("tracks.mkv").toLocalFile());
            QVERIFY(video);
            QVERIFY2(qAbs(video->durationMs - 10'000) < 200, qPrintable(QString::number(video->durationMs)));
            QVERIFY(video->width > 0 && video->height > 0);
            QVERIFY(!video->codec.isEmpty());
            QVERIFY(video->picture.startsWith("\xFF\xD8\xFF")); // JPEG
            QVERIFY(!probe.readVideo(fixture("extra.srt").toLocalFile()));
            QVERIFY(!probe.readVideo(fixture("missing.mkv").toLocalFile()));
            QVERIFY(!probe.readVideo(QStringLiteral(TEMPEST_FIXTURES "/Music/sample.mp3"))); // Has no moving picture.
        }
    }

    void readsChapters()
    {
        MpvPlaybackEngine engine(createMpv(MpvMode::Headless));
        engine.load(fixture("chapters.mkv"));
        QTRY_COMPARE(engine.chapters().size(), 3);
        QCOMPARE(engine.chapters().at(1), (Chapter{QStringLiteral("The Battle"), 2000}));
        engine.load(fixture("described.mkv")); // Only in the description.
        QTRY_COMPARE(engine.chapters(), (QList<Chapter>{{QStringLiteral("Intro"), 0},
                                                       {QStringLiteral("Part two"), 2000},
                                                       {QStringLiteral("The end"), 4000}}));
        engine.load(fixture("tracks.mkv"));
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);
        QTRY_VERIFY(engine.chapters().isEmpty());
    }

    void listsAndSwitchesTracks()
    {
        MpvPlaybackEngine engine(createMpv(MpvMode::Headless));
        engine.load(fixture("tracks.mkv"));
        QTRY_COMPARE(engine.tracks().size(), 4);
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);
        const MediaTrack commentary = engine.tracks().at(1);
        QCOMPARE(commentary.kind, TrackKind::Audio);
        QCOMPARE(commentary.id, 2);
        QCOMPARE(commentary.title, QStringLiteral("Commentary"));
        QCOMPARE(commentary.language, QStringLiteral("eng"));
        QCOMPARE(commentary.codec, QStringLiteral("opus"));
        QCOMPARE(commentary.channels, 1);
        QCOMPARE(engine.tracks().at(3).codec, QStringLiteral("ass"));

        QTRY_COMPARE(selected(engine, TrackKind::Subtitle), 1); // Marked as default.
        engine.selectTrack(TrackKind::Audio, 2);
        engine.selectTrack(TrackKind::Subtitle, 0);
        QTRY_COMPARE(selected(engine, TrackKind::Audio), 2);
        QTRY_COMPARE(selected(engine, TrackKind::Subtitle), 0);
        engine.stop();
        QVERIFY(engine.tracks().isEmpty());
    }

    void startsWithThePreferredLanguage()
    {
        MpvPlaybackEngine engine(createMpv(MpvMode::Headless));
        engine.load(fixture("tracks.mkv"));
        QTRY_COMPARE(selected(engine, TrackKind::Audio), 1);
        engine.stop();
        engine.setAudioLanguages({QStringLiteral("en"), QStringLiteral("eng")});
        engine.load(fixture("tracks.mkv"));
        QTRY_COMPARE(selected(engine, TrackKind::Audio), 2);
    }

    void addsAndMovesSubtitles()
    {
        const MpvHandle mpv = createMpv(MpvMode::Headless);
        const auto property = [&](const char *name) {
            char *value = mpv_get_property_string(mpv.get(), name);
            const QString text = QString::fromUtf8(value);
            mpv_free(value);
            return text;
        };
        MpvPlaybackEngine engine(mpv);
        QSignalSpy rejected(&engine, &IPlaybackEngine::subtitlesRejected);
        engine.load(fixture("tracks.mkv"));
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);
        QTRY_COMPARE(property("sub-text"), QStringLiteral("Good morning"));
        engine.addSubtitles(fixture("extra.srt"));
        QTRY_COMPARE(engine.tracks().size(), 5);
        QTRY_COMPARE(selected(engine, TrackKind::Subtitle), 3);
        QTRY_COMPARE(property("sub-text"), QStringLiteral("おはよう"));
        QCOMPARE(rejected.count(), 0);
        engine.addSubtitles(fixture("missing.srt"));
        QTRY_COMPARE(rejected.count(), 1);

        engine.setDelay(TrackKind::Subtitle, 5000); // Not due yet.
        QTRY_COMPARE(property("sub-text"), QString());
        engine.setDelay(TrackKind::Audio, -250);
        QTRY_COMPARE(property("audio-delay").toDouble(), -0.25);
    }

    void stylesSubtitles()
    {
        const MpvHandle mpv = createMpv(MpvMode::Headless);
        const auto property = [&](const char *name) {
            char *value = mpv_get_property_string(mpv.get(), name);
            const QString text = QString::fromUtf8(value);
            mpv_free(value);
            return text.toUpper();
        };
        MpvPlaybackEngine engine(mpv);
        SubtitleStyle style;
        style.font = QStringLiteral("Arial");
        style.size = 1.5;
        style.color = QStringLiteral("#FFEB3B");
        style.opacity = 0.5;
        style.shadow = 2;
        style.raised = 0.25;
        engine.setSubtitleStyle(style);
        QTRY_COMPARE(property("sub-pos").toDouble(), 75.0);
        QCOMPARE(property("sub-font"), QStringLiteral("ARIAL"));
        QCOMPARE(property("sub-font-size").toDouble(), 82.5);
        QCOMPARE(property("sub-color"), QStringLiteral("#80FFEB3B"));
        QCOMPARE(property("sub-shadow-offset").toDouble(), 2.0);
        QCOMPARE(property("sub-border-style"), QStringLiteral("OUTLINE-AND-SHADOW"));

        style.backgroundColor = QStringLiteral("#102030");
        style.backgroundOpacity = 1;
        style.always = true;
        engine.setSubtitleStyle(style);
        QTRY_COMPARE(property("sub-ass-override"), QStringLiteral("FORCE"));
        QCOMPARE(property("sub-border-style"), QStringLiteral("BACKGROUND-BOX"));
        QCOMPARE(property("sub-back-color"), QStringLiteral("#FF102030"));
    }

    void addsSubtitlesThatCameAsText()
    {
        const MpvHandle mpv = createMpv(MpvMode::Headless);
        MpvPlaybackEngine engine(mpv);
        StreamRequest stream{.source = fixture("tracks.mkv")};
        stream.subtitles.append({.source = {}, .label = QStringLiteral("Decoded"),
                                 .text = QStringLiteral("1\n00:00:00,000 --> 00:00:10,000\nFrom a website\n")});
        engine.prepare(stream);
        engine.load(stream.source);
        QTRY_COMPARE(engine.tracks().size(), 5);
        const QList<MediaTrack> tracks = engine.tracks();
        QVERIFY(std::ranges::any_of(tracks, [](const MediaTrack &track) { return track.title == u"Decoded"; }));
    }

    void shapesAndSavesPictures()
    {
        MpvPlaybackEngine engine(createMpv(MpvMode::Headless));
        QSignalSpy taken(&engine, &IPlaybackEngine::screenshotTaken);
        QTemporaryDir folder;
        int number = 0;
        const auto picture = [&] {
            const QString path = folder.filePath(QStringLiteral("ä %1.png").arg(++number));
            taken.clear();
            engine.takeScreenshot(path, false);
            [&] { QTRY_COMPARE(taken.size(), 1); }();
            return taken.constFirst().at(1).toBool() ? QImage(path).size() : QSize();
        };
        QCOMPARE(picture(), QSize()); // Nothing is loaded.
        engine.load(fixture("tracks.mkv"));
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);
        QTRY_VERIFY(engine.streamStats().width > 0);
        const QSize whole(engine.streamStats().width, engine.streamStats().height);
        QCOMPARE(picture(), whole);

        const double wide = 2.0 * whole.width() / whole.height();
        engine.setPictureShape({.crop = wide});
        QTRY_COMPARE(picture(), QSize(whole.width(), whole.height() / 2));
        engine.setPictureShape({.crop = wide / 4});
        QTRY_COMPARE(picture(), QSize(whole.width() / 2, whole.height()));
        engine.setPictureShape({.aspect = wide});
        QTRY_COMPARE(engine.streamStats().width, 2 * whole.width());
        engine.setPictureShape({.aspect = wide, .crop = wide}); // Nothing left to cut.
        QTRY_COMPARE(picture().height(), whole.height());
        engine.setPictureShape({});
        QTRY_COMPARE(picture(), whole);
        engine.takeScreenshot(folder.filePath(QStringLiteral("missing/a.png")), true);
        QTRY_COMPARE(taken.constLast().at(1).toBool(), false);
    }

    void stepsThroughPictures()
    {
        MpvPlaybackEngine engine(createMpv(MpvMode::Headless));
        engine.load(fixture("tracks.mkv"), {.startMs = 2000});
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);
        QTRY_VERIFY(engine.hasVideo());
        engine.stepFrame(true);
        QTRY_COMPARE(engine.state(), PlaybackState::Paused);
        QTest::qWait(200);
        const qint64 start = engine.positionMs();
        engine.stepFrame(true);
        QTRY_VERIFY(engine.positionMs() > start);
        QVERIFY2(engine.positionMs() - start < 200, qPrintable(QString::number(engine.positionMs() - start)));
        QTest::qWait(200);
        QCOMPARE(engine.state(), PlaybackState::Paused);
        engine.stepFrame(false);
        QTRY_COMPARE(engine.positionMs(), start);
    }
};

QTEST_GUILESS_MAIN(TestVideoFile)
#include "tst_videofile.moc"
