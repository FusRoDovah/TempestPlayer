#include "MpvPlaybackEngine.h"
#include "VideoProbe.h"

#include <QSignalSpy>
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
};

QTEST_GUILESS_MAIN(TestVideoFile)
#include "tst_videofile.moc"
