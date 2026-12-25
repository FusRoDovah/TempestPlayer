#include "Controllers/SubtitleStyleController.h"
#include "JsonSettingsStore.h"
#include "Support/FakePlaybackEngine.h"

#include <QSignalSpy>
#include <QTest>

using namespace tempest;

class TestSubtitleStyle : public QObject {
    Q_OBJECT

    const QVariantList m_fonts{QVariantMap{{QStringLiteral("value"), QStringLiteral("Ubuntu")}},
                               QVariantMap{{QStringLiteral("value"), QStringLiteral("Roboto")}}};

private slots:
    void remembersTheLook()
    {
        FakePlaybackEngine engine;
        JsonSettingsStore settings{QString()};
        {
            SubtitleStyleController look(engine, settings, m_fonts);
            QVERIFY(look.isDefault());
            QCOMPARE(engine.subtitleStyle().font, QStringLiteral("Ubuntu"));
            QSignalSpy changed(&look, &SubtitleStyleController::changed);
            QVERIFY(look.setProperty("font", QStringLiteral("Roboto")));
            QVERIFY(look.setProperty("size", 1.5));
            QVERIFY(look.setProperty("bold", true));
            QVERIFY(look.setProperty("backgroundOpacity", 1.0)); // A whole number in the file.
            QVERIFY(look.setProperty("color", QStringLiteral("#FFEB3B")));
            QCOMPARE(changed.count(), 5);
            QVERIFY(!look.isDefault());
        }
        const SubtitleStyle chosen = engine.subtitleStyle();
        QCOMPARE(chosen.font, QStringLiteral("Roboto"));
        QCOMPARE(chosen.size, 1.5);
        QCOMPARE(chosen.backgroundOpacity, 1.0);

        FakePlaybackEngine restarted;
        SubtitleStyleController look(restarted, settings, m_fonts);
        QVERIFY(restarted.subtitleStyle() == chosen);
        look.reset();
        QVERIFY(look.isDefault());
        QCOMPARE(restarted.subtitleStyle().size, 1.0);
        QVERIFY(SubtitleStyleController(restarted, settings, m_fonts).isDefault());
    }

    void ignoresNonsense()
    {
        FakePlaybackEngine engine;
        JsonSettingsStore settings{QString()};
        settings.setValue(QStringLiteral("subtitles.font"), QStringLiteral("Gone"));
        settings.setValue(QStringLiteral("subtitles.color"), QStringLiteral("red;"));
        settings.setValue(QStringLiteral("subtitles.size"), 900);
        settings.setValue(QStringLiteral("subtitles.outline"), QStringLiteral("thick"));
        const SubtitleStyleController look(engine, settings, m_fonts);
        QCOMPARE(engine.subtitleStyle().font, QStringLiteral("Ubuntu"));
        QCOMPARE(engine.subtitleStyle().color, QStringLiteral("#FFFFFF"));
        QCOMPARE(engine.subtitleStyle().size, 2.0);
        QCOMPARE(engine.subtitleStyle().outline, 3.0);
    }
};

QTEST_GUILESS_MAIN(TestSubtitleStyle)
#include "tst_subtitlestyle.moc"
