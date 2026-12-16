#include "Models/PlayQueue.h"
#include "Services/M3uFile.h"

#include <QAbstractItemModelTester>
#include <QTest>

using namespace tempest;

class TestPlayQueue : public QObject {
    Q_OBJECT

    static QList<TrackItem> tracks(const QString &names)
    {
        QList<TrackItem> result;
        for (const QChar name : names)
            result.append({.id = name, .title = name, .durationMs = 1000});
        return result;
    }

    static QString names(const PlayQueue &queue)
    {
        QString result;
        for (int i = 0; i < queue.count(); ++i) {
            const QString title = queue.items().at(i).title;
            result += i == queue.currentIndex() ? title.toUpper() : title;
        }
        return result;
    }

private slots:
    void editsKeepTheCurrentTrack()
    {
        PlayQueue queue;
        QAbstractItemModelTester tester(&queue);
        queue.replace(tracks(QStringLiteral("abcd")), 1);
        QCOMPARE(queue.totalMs(), 4000);
        queue.insertNext(tracks(QStringLiteral("xy")));
        QCOMPARE(names(queue), QStringLiteral("aBxycd"));
        queue.append(tracks(QStringLiteral("z")));
        queue.move(0, 3);
        QCOMPARE(names(queue), QStringLiteral("Bxyacdz"));
        queue.move(6, 0);
        QCOMPARE(names(queue), QStringLiteral("zBxyacd"));
        queue.move(1, 6);
        QCOMPARE(names(queue), QStringLiteral("zxyacdB"));
        queue.move(2, 2);
        queue.move(9, 0);
        queue.remove(0);
        QCOMPARE(names(queue), QStringLiteral("xyacdB"));
        queue.setCurrentIndex(2);
        queue.remove(2); // The one after it has to follow.
        QCOMPARE(names(queue), QStringLiteral("xYcdb"));
        queue.remove(9);
        queue.clear();
        QCOMPARE(queue.currentIndex(), -1);
        queue.insertNext(tracks(QStringLiteral("a")));
        QCOMPARE(queue.count(), 1);
    }

    void shufflesAndRestoresTheOrder()
    {
        PlayQueue queue;
        QAbstractItemModelTester tester(&queue);
        const QString all = QStringLiteral("abcdefghijklmnopqrstuvwxyz");
        queue.replace(tracks(all), 5);
        queue.setShuffled(true);
        QCOMPARE(queue.currentIndex(), 0);
        QVERIFY(names(queue).startsWith(u'F'));
        QVERIFY(names(queue).toLower() != u'f' + QString(all).remove(u'f')); // Fails once in 10^25 runs.
        QString sorted = names(queue).toLower();
        std::ranges::sort(sorted);
        QCOMPARE(sorted, all);

        queue.insertNext(tracks(QStringLiteral("1")));
        QCOMPARE(names(queue).at(1), u'1');
        queue.remove(static_cast<int>(names(queue).indexOf(u'c')));
        queue.setShuffled(false);
        QCOMPARE(names(queue), QStringLiteral("abdeF1ghijklmnopqrstuvwxyz"));
    }

    void readsAndWritesM3u()
    {
        const QByteArray content = "\xEF\xBB\xBF#EXTM3U\r\n#EXTINF:12,x\r\nsub\\\xE5\xA4\xA7.flac\r\n\r\n"
                                   "D:\\Music\\a.mp3\r\n../b.mp3\r\nhttps://example.org/c.mp3\r\nfile:///D:/d%20e.mp3";
        QCOMPARE(parseM3u(content, QStringLiteral("C:/lists")),
                 (QStringList{QStringLiteral("C:/lists/sub/大.flac"), QStringLiteral("D:/Music/a.mp3"),
                              QStringLiteral("C:/b.mp3"), QStringLiteral("D:/d e.mp3")}));

        QList<TrackItem> list = tracks(QStringLiteral("ab"));
        list[0].path = QStringLiteral("C:/lists/sub/大.flac");
        list[0].artist = QStringLiteral("Rimuru");
        list[1].path = QStringLiteral("D:/Music/a.mp3");
        const QByteArray written = writeM3u(list, QStringLiteral("C:/lists"));
        QVERIFY(written.contains("#EXTINF:1,Rimuru - a\nsub\\"));
        QCOMPARE(parseM3u(written, QStringLiteral("C:/lists")), (QStringList{list[0].path, list[1].path}));
    }
};

QTEST_GUILESS_MAIN(TestPlayQueue)
#include "tst_playqueue.moc"
