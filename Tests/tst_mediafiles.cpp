#include "MediaFiles.h"
#include "TagReader.h"
#include "TagWriter.h"

#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QTemporaryDir>
#include <QTest>

#include <windows.h>

using namespace tempest;

class TestMediaFiles : public QObject {
    Q_OBJECT

    QTemporaryDir m_dir;
    MediaFiles m_files{ArtworkCache(m_dir.filePath(QStringLiteral("artwork")))};

    static QString fixture(const QString &name)
    {
        return QStringLiteral(TEMPEST_FIXTURES "/Music/") + name;
    }

private slots:
    void readsEveryFormat_data()
    {
        QTest::addColumn<QString>("file");
        QTest::addColumn<QString>("codec");
        QTest::addColumn<int>("sampleRate");
        QTest::addColumn<int>("bitDepth");
        QTest::addColumn<bool>("hasCover");
        QTest::newRow("flac") << "sample.flac" << "FLAC" << 48000 << 24 << true;
        QTest::newRow("mp3") << "sample.mp3" << "MP3" << 48000 << 0 << true;
        QTest::newRow("m4a") << "sample.m4a" << "AAC" << 48000 << 0 << true;
        QTest::newRow("opus") << "sample.opus" << "Opus" << 48000 << 0 << false;
        QTest::newRow("ogg") << "sample.ogg" << "Vorbis" << 48000 << 0 << false;
        QTest::newRow("wav") << "sample.wav" << "WAV" << 16000 << 16 << false;
        QTest::newRow("aac") << "sample.aac" << "AAC" << 48000 << 0 << false;
    }

    void readsEveryFormat()
    {
        QFETCH(QString, file);
        QFETCH(int, sampleRate);
        QFETCH(int, bitDepth);
        QFETCH(bool, hasCover);

        const auto track = m_files.readMetadata(fixture(file));
        QVERIFY(track);
        QTEST(track->codec, "codec");
        QCOMPARE(track->sampleRate, sampleRate);
        QCOMPARE(track->bitDepth, bitDepth);
        QCOMPARE(track->channels, 1);
        QVERIFY2(qAbs(track->durationMs - 1000) < 120, qPrintable(QString::number(track->durationMs)));
        QCOMPARE(!track->artwork.isEmpty(), hasCover);
        if (file == u"sample.aac") {
            QCOMPARE(track->title, QStringLiteral("sample")); // No tags in this format.
            return;
        }
        QCOMPARE(track->title, QStringLiteral("大賢者"));
        QCOMPARE(track->artists, QStringList{QStringLiteral("Rimuru")});
        QCOMPARE(track->album, QStringLiteral("Tempest Resonance"));
        QCOMPARE(track->genres, QStringList{QStringLiteral("Soundtrack")});
        QCOMPARE(track->year, 2026);
        QCOMPARE(track->trackNumber, 3);
        if (file == u"sample.wav")
            return; // FFmpeg writes only the basic WAV tags.
        QCOMPARE(track->albumArtist, QStringLiteral("Jura Orchestra"));
        QCOMPARE(track->discNumber, 1);
        if (file != u"sample.m4a") // FFmpeg drops ReplayGain here.
            QCOMPARE(track->trackGain, std::optional(-2.4));
    }

    void writesEveryFormat_data()
    {
        QTest::addColumn<QString>("file");
        for (const char *name : {"flac", "mp3", "m4a", "opus", "ogg", "wav", "aac"})
            QTest::newRow(name) << QStringLiteral("sample.") + QLatin1String(name);
    }

    void writesEveryFormat()
    {
        QFETCH(QString, file);
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("転生 ") + file);
        QVERIFY(QFile::copy(fixture(file), path));
        TagWriter writer;
        const QByteArray cover = writer.prepareCover(QStringLiteral(TEMPEST_FIXTURES "/cover.png"));
        QVERIFY(!cover.isEmpty());
        const TagChanges all{
            .title = QStringLiteral("新しい Title"),
            .artists = QStringList{QStringLiteral("Earth, Wind & Fire"), QStringLiteral("Måneskin")},
            .albumArtist = QStringLiteral("Someone"),
            .album = QStringLiteral("Other; Album / One"),
            .genres = QStringList{QStringLiteral("Rock"), QStringLiteral("Soul")},
            .year = 1999,
            .trackNumber = 7,
            .discNumber = 2,
            .cover = cover,
        };
        QCOMPARE(writer.writeTags(path, all), TagWriteResult::Saved);
        auto track = m_files.readMetadata(path);
        QVERIFY(track);
        QCOMPARE(track->title, *all.title);
        QCOMPARE(track->artists, *all.artists);
        QCOMPARE(track->albumArtist, *all.albumArtist);
        QCOMPARE(track->album, *all.album);
        QCOMPARE(track->genres, *all.genres);
        QCOMPARE(track->year, 1999);
        QCOMPARE(track->trackNumber, 7);
        QCOMPARE(track->discNumber, 2);
        QCOMPARE(track->artwork, cover);

        // One field, and nothing else.
        QCOMPARE(writer.writeTags(path, {.album = QString(), .cover = QByteArray()}), TagWriteResult::Saved);
        track = m_files.readMetadata(path);
        QVERIFY(track);
        QVERIFY(track->album.isEmpty());
        QVERIFY(track->artwork.isEmpty());
        QCOMPARE(track->title, *all.title);
        QCOMPARE(track->artists, *all.artists);
        // No copy is left behind.
        QCOMPARE(QDir(dir.path()).entryList(QDir::Files | QDir::Hidden).size(), 1);
        QVERIFY(!QFileInfo(path).isHidden());
    }

    void leavesFilesAloneOnFailure()
    {
        QTemporaryDir dir;
        TagWriter writer;
        const QString path = dir.filePath(QStringLiteral("a.flac"));
        QVERIFY(QFile::copy(fixture(QStringLiteral("sample.flac")), path));
        const auto content = [&] {
            QFile file(path);
            return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
        };
        const QByteArray before = content();
        const TagChanges change{.title = QStringLiteral("New")};

        QVERIFY(SetFileAttributesW(path.toStdWString().c_str(), FILE_ATTRIBUTE_READONLY));
        QCOMPARE(writer.writeTags(path, change), TagWriteResult::Blocked);
        QVERIFY(SetFileAttributesW(path.toStdWString().c_str(), FILE_ATTRIBUTE_NORMAL));

        // Another program reads it and allows no replacement.
        HANDLE open = CreateFileW(path.toStdWString().c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        QVERIFY(open != INVALID_HANDLE_VALUE);
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral("Could not replace")));
        QCOMPARE(writer.writeTags(path, change), TagWriteResult::Blocked);
        CloseHandle(open);
        QCOMPARE(content(), before);
        QCOMPARE(QDir(dir.path()).entryList(QDir::Files | QDir::Hidden).size(), 1);

        // mpv does allow it, and goes on with the old content.
        open = CreateFileW(path.toStdWString().c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
        QVERIFY(open != INVALID_HANDLE_VALUE);
        QCOMPARE(writer.writeTags(path, change), TagWriteResult::Saved);
        CloseHandle(open);
        QCOMPARE(m_files.readMetadata(path)->title, QStringLiteral("New"));

        QCOMPARE(writer.writeTags(dir.filePath(QStringLiteral("absent.mp3")), change), TagWriteResult::Unreadable);
        QVERIFY(writer.prepareCover(path).isEmpty());
    }

    void writesLongPaths()
    {
        QTemporaryDir dir;
        QString folder = dir.path();
        for (int i = 0; i < 6; ++i)
            folder += u'/' + QString(50, u'x');
        QVERIFY(QDir().mkpath(folder));
        const QString path = folder + u'/' + QString(200, u'y') + QStringLiteral(".mp3");
        QVERIFY(QFile::copy(fixture(QStringLiteral("sample.mp3")), path));
        QCOMPARE(TagWriter().writeTags(path, {.trackNumber = 12}), TagWriteResult::Saved);
        QCOMPARE(m_files.readMetadata(path)->trackNumber, 12);
    }

    void rejectsUnusableFiles()
    {
        const auto write = [this](const QString &name, const QByteArray &data) {
            QFile file(m_dir.filePath(name));
            return file.open(QIODevice::WriteOnly) && file.write(data) == data.size();
        };
        QVERIFY(write(QStringLiteral("empty.mp3"), {}));
        QVERIFY(write(QStringLiteral("text.flac"), "this is not music"));
        QFile whole(fixture(QStringLiteral("sample.ogg")));
        QVERIFY(whole.open(QIODevice::ReadOnly));
        QVERIFY(write(QStringLiteral("cut.ogg"), whole.read(40)));
        for (const auto &name : {"empty.mp3", "text.flac", "cut.ogg", "absent.mp3"})
            QVERIFY2(!m_files.readMetadata(m_dir.filePath(QLatin1String(name))), name);
        QVERIFY(m_files.contentHash(m_dir.filePath(QStringLiteral("absent.mp3"))).isEmpty());
    }

    void readsUnicodeAndLongPaths()
    {
        QString folder = m_dir.filePath(QStringLiteral("転生したらスライムだった件"));
        for (int i = 0; i < 6; ++i)
            folder += u'/' + QString(50, u'x');
        QVERIFY(QDir().mkpath(folder));
        const QString path = folder + QStringLiteral("/大賢者 🎵.flac");
        QVERIFY(path.size() > 300);
        QVERIFY(QFile::copy(fixture(QStringLiteral("sample.flac")), path));
        QVERIFY(m_files.readMetadata(path));
        QCOMPARE(m_files.contentHash(path), m_files.contentHash(fixture(QStringLiteral("sample.flac"))));
    }

    void tellsContentApart()
    {
        QVERIFY(m_files.contentHash(fixture(QStringLiteral("sample.flac")))
                != m_files.contentHash(fixture(QStringLiteral("sample.mp3"))));
    }

    void cachesArtworkOnceAndSmaller()
    {
        QImage picture(1500, 1000, QImage::Format_RGB32);
        picture.fill(Qt::blue);
        QByteArray data;
        QBuffer buffer(&data);
        QVERIFY(picture.save(&buffer, "PNG"));

        const QString key = m_files.cacheArtwork(data);
        QVERIFY(!key.isEmpty());
        QCOMPARE(m_files.cacheArtwork(data), key);
        const QImage cached(ArtworkCache(m_dir.filePath(QStringLiteral("artwork"))).pathFor(key));
        QCOMPARE(cached.size(), QSize(600, 400));
        QVERIFY(m_files.cacheArtwork("not a picture").isEmpty());
        QVERIFY(m_files.cacheArtwork({}).isEmpty());
    }

    void findsCoverNextToMusic()
    {
        QVERIFY(m_files.folderArtwork(m_dir.path()).isEmpty());
        QVERIFY(QFile::copy(QStringLiteral(TEMPEST_FIXTURES "/cover.png"), m_dir.filePath(QStringLiteral("Cover.PNG"))));
        QVERIFY(!m_files.folderArtwork(m_dir.path()).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestMediaFiles)
#include "tst_mediafiles.moc"
