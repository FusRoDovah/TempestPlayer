#include "Controllers/HomeShareController.h"

#include <QJsonArray>
#include <QTimeZone>
#include <QTest>

using namespace tempest;

class HomeShareTest : public QObject {
    Q_OBJECT

private slots:
    void describesWhatWasPlayed()
    {
        HistoryItem song;
        song.title = QStringLiteral("Resonance");
        song.subtitle = QStringLiteral("HOME");
        song.path = QStringLiteral("C:/Music/Resonance.flac");
        song.startedAtMs = QDateTime(QDate(2026, 12, 21), QTime(12, 0), QTimeZone::UTC).toMSecsSinceEpoch();
        song.durationMs = 200'000;
        song.endPositionMs = 50'000;
        HistoryItem stream;
        stream.title = QStringLiteral("A stream");
        stream.kind = MediaKind::Video;
        stream.path = QStringLiteral("https://www.youtube.com/watch?v=x");
        stream.completed = true;
        HistoryItem nameless;

        const QJsonObject file = HomeShareController::activity({song, stream, nameless},
                                                               QDateTime(QDate(2026, 12, 21), QTime(13, 0), QTimeZone::UTC));
        QCOMPARE(file.value(QStringLiteral("activityFile")).toInt(), 1);
        QCOMPARE(file.value(QStringLiteral("app")).toString(), QStringLiteral("tempestplayer"));
        QCOMPARE(file.value(QStringLiteral("updatedAt")).toString(), QStringLiteral("2026-12-21T13:00:00Z"));
        const QJsonArray items = file.value(QStringLiteral("items")).toArray();
        QCOMPARE(items.size(), 2); // nothing without a title
        const QJsonObject first = items.at(0).toObject();
        QCOMPARE(first.value(QStringLiteral("kind")).toString(), QStringLiteral("track"));
        QCOMPARE(first.value(QStringLiteral("at")).toString(), QStringLiteral("2026-12-21T12:00:00Z"));
        QCOMPARE(first.value(QStringLiteral("progress")).toDouble(), 0.25);
        QCOMPARE(first.value(QStringLiteral("path")).toString(), QStringLiteral("C:\\Music\\Resonance.flac"));
        const QJsonObject second = items.at(1).toObject();
        QCOMPARE(second.value(QStringLiteral("kind")).toString(), QStringLiteral("video"));
        QCOMPARE(second.value(QStringLiteral("progress")).toDouble(), 1.0);
        QVERIFY(!second.contains(QStringLiteral("path"))); // web addresses stay in Player
    }
};

QTEST_GUILESS_MAIN(HomeShareTest)
#include "tst_homeshare.moc"
