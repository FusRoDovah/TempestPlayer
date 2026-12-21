#include "Controllers/LookController.h"
#include "JsonSettingsStore.h"
#include "MotifArt.h"
#include "SharedThemeFolder.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>

using namespace tempest;

namespace {

QByteArray readFile(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

QStringList strings(const QJsonValue &list)
{
    QStringList out;
    for (const QJsonValue &v : list.toArray())
        out.append(v.toString());
    return out;
}

/// Whether anything was drawn.
bool drawn(const QImage &image)
{
    for (int y = 0; y < image.height(); ++y)
        for (int x = 0; x < image.width(); ++x)
            if (qAlpha(image.pixel(x, y)) > 0)
                return true;
    return false;
}

QByteArray art(const QByteArray &inside)
{
    return "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 1280 900' fill='none'>" + inside + "</svg>";
}

} // namespace

/// The background art of a theme (motif.svg), split into parts the player can draw and move.
class TestMotif : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_dir;
    static QString bundled() { return QStringLiteral(TEMPEST_THEMES_DIR); }

private slots:
    void theAllowlistIsTheOneOfTheThemeFormat()
    {
        const QJsonObject allow = QJsonDocument::fromJson(readFile(bundled() + QStringLiteral("/schema/motif-allowlist.json"))).object();
        QCOMPARE(allow[QStringLiteral("allowlistVersion")].toInt(), 1);
        QCOMPARE(motif::allowedElements(), strings(allow[QStringLiteral("elements")]));
        QCOMPARE(motif::allowedAttributes(), strings(allow[QStringLiteral("attributes")]));
        QCOMPARE(motif::animationClasses(), strings(allow[QStringLiteral("animationClasses")]));
    }

    void everyBuiltInArtSplitsAndDraws()
    {
        int themes = 0;
        for (const QString &id : QDir(bundled() + QStringLiteral("/themes")).entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            const QByteArray svg = readFile(bundled() + QStringLiteral("/themes/%1/motif.svg").arg(id));
            if (svg.isEmpty())
                continue;
            ++themes;
            const QList<MotifPart> parts = motif::split(svg);
            QVERIFY2(parts.size() > 1, qPrintable(id));
            QVERIFY(parts.first().animations.isEmpty()); // the still part first
            QCOMPARE(parts.first().box, QRectF(0, 0, 1280, 900));
            QVERIFY2(drawn(motif::render(parts.first(), QSize(320, 225))), qPrintable(id));
            for (const MotifPart &part : parts.mid(1)) {
                QVERIFY2(!part.animations.isEmpty(), qPrintable(id));
                QVERIFY2(part.box.width() > 0 && part.box.height() > 0, qPrintable(id));
                QVERIFY2(part.box.intersects(QRectF(-400, -400, 2080, 1700)), qPrintable(id)); // where the art is
                QVERIFY2(part.box.adjusted(-1, -1, 1, 1).contains(part.origin) || part.animations.contains(QStringLiteral("tm-neon"))
                             || part.animations.contains(QStringLiteral("tm-grid-line")) || part.animations.contains(QStringLiteral("tm-scanline")),
                         qPrintable(id));
                const QSize size(qMax(1, int(part.box.width() / 4)), qMax(1, int(part.box.height() / 4)));
                QVERIFY2(drawn(motif::render(part, size)), qPrintable(QStringLiteral("%1 %2").arg(id, part.animations.join(' '))));
            }
        }
        QVERIFY(themes >= 7);
    }

    void onlyWhatThemesMayContainGetsThrough()
    {
        const QList<MotifPart> parts = motif::split(art("<script>alert(1)</script>"
            "<image href='C:/Windows/secret.png' width='10' height='10'/>"
            "<foreignObject><div>x</div></foreignObject>"
            "<circle cx='10' cy='10' r='5' onload='alert(1)' style='fill:red' class='tm-spin evil' fill='url(http://example.com/#x)' stroke='url(#ok)'/>"
            "<rect x='0' y='0' width='5' height='5' fill='#4ADE80'/>"));
        QCOMPARE(parts.size(), 2);
        for (const MotifPart &part : parts)
            for (const char *bad : {"script", "alert", "image", "secret", "foreignObject", "onload", "style", "evil", "example.com"})
                QVERIFY2(!part.svg.contains(bad), bad);
        QVERIFY(parts[1].svg.contains("url(#ok)"));
        QCOMPARE(parts[1].animations, QStringList{QStringLiteral("tm-spin")});

        QVERIFY(motif::split("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 100 100'><rect width='5' height='5'/></svg>").isEmpty());
        QVERIFY(motif::split("<!DOCTYPE svg [<!ENTITY x \"y\">]>" + art("<rect width=\"5\" height=\"5\"/>")).isEmpty());
        QVERIFY(motif::split("not svg at all").isEmpty());
        QVERIFY(motif::split(art(QByteArray(300000, ' '))).isEmpty());
    }

    void anAnimationTakesThePlaceOfTheOwnTransform()
    {
        // As in a browser: the CSS animation's transform replaces transform="...", and it turns around the part.
        const QList<MotifPart> parts = motif::split(art("<g transform='translate(100 50)'>"
            "<g class='tm-palm' transform='translate(175 580)'><rect x='0' y='0' width='40' height='200' fill='#4ADE80'/></g>"
            "<g class='tm-neon' transform='translate(300 300)' opacity='0.4'><rect width='10' height='10' fill='#FFF'/></g>"
            "<g class='tm-shard' opacity='0.3'><circle cx='500' cy='500' r='10' fill='#FFF'/>"
            "<g class='tm-spin'><circle cx='500' cy='500' r='4' fill='#FFF'/></g></g>"
            "<path class='tm-rail-flow' d='M0 0 L10 10' stroke='#FFF'/>"
            "</g>"));
        QCOMPARE(parts.size(), 4); // still, palm, neon, shard (with its spinning circle inside)
        const MotifPart &palm = parts[1];
        QVERIFY(!palm.svg.contains("translate(175 580)"));
        QVERIFY(palm.svg.contains("translate(100 50)")); // the groups around it stay
        QCOMPARE(palm.origin, QPointF(120, 250));         // bottom centre of the rectangle, moved by the group
        QVERIFY(parts[2].svg.contains("translate(300 300)")); // tm-neon only fades
        QVERIFY(!parts[2].svg.contains("opacity=\"0.4\""));   // ...and its fading replaces the own opacity
        QVERIFY(!parts[3].svg.contains("opacity=\"0.3\""));
        QCOMPARE(parts[3].origin, QPointF(600, 550));
        QVERIFY(parts[0].svg.contains("tm-rail-flow")); // a moving dash pattern stays still
        QVERIFY(!parts[0].svg.contains("tm-palm"));
    }

    void thePlayerShowsTheArtOfItsTheme()
    {
        const QString root = m_dir.filePath(QStringLiteral("Tempest"));
        SharedThemeFolder folder(QStringLiteral("tempestplayer"), root, bundled());
        JsonSettingsStore settings(m_dir.filePath(QStringLiteral("settings.json")));
        LookController look(folder, settings);
        QVERIFY(look.showsArt()); // on unless switched off
        QVERIFY(look.choose(QStringLiteral("retrowave")));
        const QVariantList parts = look.motifParts();
        QVERIFY(parts.size() > 5);
        QCOMPARE(parts.size(), look.motif().size());
        QCOMPARE(parts.first().toMap()[QStringLiteral("width")].toDouble(), 1280.0);
        QVERIFY(look.motifOpacity() > 0 && look.motifOpacity() <= 1);
        const QString key = look.motifKey();
        // Whatever draws the parts hears of new art before QML does, which asks for the pictures at once.
        QString heard;
        bool before = false;
        connect(&look, &LookController::motifReplaced, this, [&] { heard = look.motifKey(); });
        connect(&look, &LookController::changed, this, [&] { before = before || heard == look.motifKey(); });
        QVERIFY(look.choose(QStringLiteral("default")));
        QVERIFY(look.motifKey() != key); // new art, new pictures
        QVERIFY(before);
        look.setArt(false);
        QCOMPARE(settings.value(QStringLiteral("look.art")).toBool(), false);
        QCOMPARE(folder.themes().first().motif.size(), 0); // only the current theme is split
    }
};

QTEST_MAIN(TestMotif)
#include "tst_motif.moc"
