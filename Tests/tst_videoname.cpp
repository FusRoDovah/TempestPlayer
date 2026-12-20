#include "Library/VideoName.h"

#include <QTest>

using namespace tempest;

class TestVideoName : public QObject {
    Q_OBJECT

private slots:
    void reads_data()
    {
        QTest::addColumn<QString>("path");
        QTest::addColumn<QString>("expected"); // Empty for other videos.

        const auto row = [](const char *path, const char *expected) {
            QTest::newRow(path) << QString::fromUtf8(path) << QString::fromUtf8(expected);
        };
        // Series
        row("D:/TV/The.Show.S01E02.The.Name.1080p.WEB-DL.x264-GRP.mkv", "The Show S1 E2 · The Name");
        row("D:/TV/The Show - S01E02 - The Name.mkv", "The Show S1 E2 · The Name");
        row("D:/TV/The Show - s1e2.mkv", "The Show S1 E2");
        row("D:/TV/Show.S01E02-720p.mkv", "Show S1 E2");
        row("D:/TV/Show.S01E01E02.mkv", "Show S1 E1-2");
        row("D:/TV/Show.S01E01-E02.Pilot.mkv", "Show S1 E1-2 · Pilot");
        row("D:/TV/Show.S01E01-02.mkv", "Show S1 E1-2");
        row("D:/TV/Show (2010) S02E03.mkv", "Show (2010) S2 E3");
        row("D:/TV/Show 3x07 Title.avi", "Show S3 E7 · Title");
        row("D:/TV/Show Season 2 Episode 5.mp4", "Show S2 E5");
        row("D:/TV/Trailer Park Boys S01E01.mkv", "Trailer Park Boys S1 E1");
        row("D:/TV/Show/Season 1/02 - The Name.mkv", "Show S1 E2 · The Name");
        row("D:/TV/Show/Season 1/02.mkv", "Show S1 E2");
        row("D:/TV/Show/Season 01/Show 02 [1080p].mkv", "Show S1 E2");
        row("D:/TV/Show/Staffel 2/Folge 3 - Der Name.mkv", "Show S2 E3 · Der Name");
        row("D:/TV/Show/Specials/01 - Extra.mkv", "Show S0 E1 · Extra");
        row("D:/TV/Show.S02.1080p.BluRay/S02E04.mkv", "Show S2 E4");
        row("D:/TV/Show/S01E02.mkv", "Show S1 E2");
        row("D:/TV/Show/Episode 4.mkv", "Show E4");
        row("D:/TV/Show/Show - 4.mkv", "Show E4");
        row("D:/TV/Show/Show 4.mkv", "Show E4");
        // Anime
        row("D:/Anime/[Group] That Time I Got Reincarnated - 13 [1080p][ABCD1234].mkv", "That Time I Got Reincarnated E13");
        row("D:/Anime/[Group]_Show_-_12.5v2_[720p].mkv", "Show E12.5");
        row("D:/Anime/[Group] Show S2 - 05 (1080p) [ABCD].mkv", "Show S2 E5");
        row("D:/Anime/[Group] Show 2nd Season - 05.mkv", "Show S2 E5");
        row("D:/Anime/[Group] Show 05 [1080p].mkv", "Show E5");
        row("D:/Anime/[Group] Long Show - 1071 [1080p].mkv", "Long Show E1071");
        row("D:/Anime/Show/Season 2/[Group] Show - 26 [1080p].mkv", "Show S2 E26");
        row("D:/Anime/転生したら - 03.mkv", "転生したら E3");
        row("D:/Anime/[Group] Show - NCOP1 [1080p].mkv", "");
        // Films
        row("D:/Metropolis (1927).mkv", "Metropolis (1927)");
        row("D:/Metropolis (1927) [1080p] {edition}.mkv", "Metropolis (1927)");
        row("D:/The.Big.Film.2010.Extended.1080p.BluRay.x264-GRP.mkv", "The Big Film (2010)");
        row("D:/Future 2049 2017 1080p.mkv", "Future 2049 (2017)");
        row("D:/2012.1080p.BluRay.mkv", "2012");
        row("D:/Metropolis (1927)/metropolis-restored.mkv", "Metropolis (1927)");
        row("D:/Saga Episode 4 A Film (1977).mkv", "Saga Episode 4 A Film (1977)");
        row("D:/Movies/Sunrise.mkv", "Sunrise");
        row("D:/Anime/[Group] Scarlet Bond [1080p].mkv", "Scarlet Bond");
        row("D:/Movies/Sunrise Trailer.mkv", "");
        // Anything else stays as it is.
        row("D:/Videos/VID_20240105_123456.mp4", "");
        row("D:/Videos/2024-01-05 12-30-44.mp4", "");
        row("D:/Videos/Holiday 2019.mp4", "");
        row("D:/Videos/Clip 1920x1080.mp4", "");
        row("D:/Videos/Scarlet.Bond_1080p.MKV", "");
        row("D:/Videos/Show 2.mkv", "");
        row("D:/Course/01 - Introduction.mp4", "");
        row("D:/S01E01.mkv", "");
        row("", "");
    }

    void reads()
    {
        QFETCH(QString, path);
        QFETCH(QString, expected);
        QCOMPARE(readVideoName(path).label(), expected);
    }

    void comparesTitles()
    {
        QCOMPARE(videoTitleKey(QStringLiteral("The Show's End")), videoTitleKey(QStringLiteral("the shows.end")));
        QVERIFY(videoTitleKey(QStringLiteral("Show")) != videoTitleKey(QStringLiteral("Show 2")));
        QCOMPARE(videoTitleKey(QStringLiteral("!!!")), QStringLiteral("!!!"));
    }
};

QTEST_APPLESS_MAIN(TestVideoName)
#include "tst_videoname.moc"
