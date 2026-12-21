#include "AvifImagePlugin.h"

#include <QBuffer>
#include <QFile>
#include <QImage>
#include <QImageReader>
#include <QTest>
#include <QtPlugin>

Q_IMPORT_PLUGIN(AvifImagePlugin)

class TestAvif : public QObject {
    Q_OBJECT

    static QByteArray halves()
    {
        QFile file(QStringLiteral(TEMPEST_FIXTURES "/halves.avif"));
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }
    static bool isNear(QRgb pixel, int red, int green, int blue)
    {
        return std::abs(qRed(pixel) - red) < 24 && std::abs(qGreen(pixel) - green) < 24 && std::abs(qBlue(pixel) - blue) < 24;
    }

private slots:
    void isKnown()
    {
        QVERIFY(QImageReader::supportedImageFormats().contains("avif"));
    }

    void readsByContent()
    {
        // As a website sends it: without a file name or a format.
        QByteArray data = halves();
        QVERIFY(!data.isEmpty());
        QBuffer buffer(&data);
        buffer.open(QIODevice::ReadOnly);
        QImageReader reader(&buffer);
        QCOMPARE(reader.format(), QByteArray("avif"));
        const QImage image = reader.read();
        QVERIFY2(!image.isNull(), qPrintable(reader.errorString()));
        QCOMPARE(image.size(), QSize(64, 48));
        QVERIFY(isNear(image.pixel(8, 24), 255, 0, 0));
        QVERIFY(isNear(image.pixel(56, 24), 0, 0, 255));
    }

    void scales()
    {
        QByteArray data = halves();
        QBuffer buffer(&data);
        buffer.open(QIODevice::ReadOnly);
        QImageReader reader(&buffer);
        reader.setScaledSize(QSize(32, 24));
        QCOMPARE(reader.read().size(), QSize(32, 24));
    }

    void refusesOthers()
    {
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        QImage(4, 4, QImage::Format_RGB32).save(&buffer, "PNG");
        buffer.close();
        buffer.open(QIODevice::ReadOnly);
        QVERIFY(!tempest::AvifHandler::canRead(&buffer));
        QVERIFY(buffer.pos() == 0);

        QByteArray broken = halves().left(100);
        QBuffer cut(&broken);
        cut.open(QIODevice::ReadOnly);
        QImageReader reader(&cut, "avif");
        QVERIFY(reader.read().isNull());
    }
};

QTEST_GUILESS_MAIN(TestAvif)
#include "tst_avif.moc"
