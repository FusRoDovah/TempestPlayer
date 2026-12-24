#include "Controllers/LookController.h"
#include "JsonSettingsStore.h"
#include "SharedThemeFolder.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace tempest;

namespace {

QJsonObject readJson(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

void writeJson(const QString &path, const QJsonObject &content)
{
    QDir().mkpath(QFileInfo(path).path());
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(QJsonDocument(content).toJson());
}

} // namespace

/// The themes that all Tempest apps share, as TempestPlayer reads and writes them.
class TestThemes : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_dir;
    QString root() const { return m_dir.filePath(QStringLiteral("Tempest")); }
    QString config() const { return QDir(root()).filePath(QStringLiteral("theme-config.json")); }
    static QString bundled() { return QStringLiteral(TEMPEST_THEMES_DIR); }

private slots:
    void init()
    {
        QDir(root()).removeRecursively();
    }

    void withoutTheFolderTheBuiltInDefaultIsUsed()
    {
        SharedThemeFolder folder(QStringLiteral("tempestplayer"), root(), bundled());
        QCOMPARE(folder.current().id, QStringLiteral("default"));
        QCOMPARE(folder.current().colors.value(QStringLiteral("primary")), 0xFF00E5FFu);
        QCOMPARE(folder.themes().size(), 12);
        QCOMPARE(folder.themes().first().id, QStringLiteral("default"));
        QVERIFY(!QFileInfo::exists(root())); // reading never creates the folder
    }

    void theGlobalThemeAndOwnChoice()
    {
        writeJson(config(), {{QStringLiteral("configVersion"), 1}, {QStringLiteral("mode"), QStringLiteral("global-with-overrides")},
                             {QStringLiteral("global"), QStringLiteral("retrowave")}});
        SharedThemeFolder folder(QStringLiteral("tempestplayer"), root(), bundled());
        QCOMPARE(folder.current().id, QStringLiteral("retrowave")); // not in the folder yet: the built-in copy
        QCOMPARE(folder.current().headingFamily, QStringLiteral("Orbitron"));
        QSignalSpy changed(&folder, &IThemeSource::changed);
        QVERIFY(folder.choose(QStringLiteral("skyrim")));
        QCOMPARE(changed.size(), 1);
        QCOMPARE(folder.current().id, QStringLiteral("skyrim"));
        QCOMPARE(folder.own(), QStringLiteral("skyrim"));
        const QJsonObject written = readJson(config());
        QCOMPARE(written[QStringLiteral("global")].toString(), QStringLiteral("retrowave")); // others' parts stay
        QCOMPARE(written[QStringLiteral("updatedBy")].toString(), QStringLiteral("tempestplayer"));
        QVERIFY(QFileInfo::exists(QDir(root()).filePath(QStringLiteral("themes/skyrim/theme.json"))));
        QVERIFY(QFileInfo::exists(QDir(root()).filePath(QStringLiteral("themes/skyrim/motif.svg"))));
        QVERIFY(!QFileInfo::exists(QDir(root()).filePath(QStringLiteral(".lock"))));
        QVERIFY(folder.choose(QString()));
        QCOMPARE(folder.own(), QString());
        QCOMPARE(folder.current().id, QStringLiteral("retrowave"));
    }

    void oneThemeForAllAndIndividual()
    {
        writeJson(config(), {{QStringLiteral("mode"), QStringLiteral("global")}, {QStringLiteral("global"), QStringLiteral("ultrakill")},
                             {QStringLiteral("apps"), QJsonObject{{QStringLiteral("tempestplayer"),
                                 QJsonObject{{QStringLiteral("theme"), QStringLiteral("skyrim")}, {QStringLiteral("override"), true}}}}}});
        SharedThemeFolder folder(QStringLiteral("tempestplayer"), root(), bundled());
        QCOMPARE(folder.current().id, QStringLiteral("ultrakill"));
        writeJson(config(), {{QStringLiteral("mode"), QStringLiteral("individual")}, {QStringLiteral("global"), QStringLiteral("ultrakill")}});
        QCOMPARE(folder.current().id, QStringLiteral("default"));
    }

    void brokenThemesAndFoldersFallBack()
    {
        writeJson(config(), {{QStringLiteral("global"), QStringLiteral("mine")}});
        writeJson(QDir(root()).filePath(QStringLiteral("themes/mine/theme.json")),
                  {{QStringLiteral("schemaVersion"), 1}, {QStringLiteral("id"), QStringLiteral("mine")}, {QStringLiteral("name"), QStringLiteral("Mine")},
                   {QStringLiteral("colors"), QJsonObject{{QStringLiteral("primary"), QStringLiteral("#FF000080")},
                                                          {QStringLiteral("surface"), QStringLiteral("red; evil")}}}});
        SharedThemeFolder folder(QStringLiteral("tempestplayer"), root(), bundled());
        const TempestTheme mine = folder.current();
        QCOMPARE(mine.id, QStringLiteral("mine"));
        QCOMPARE(mine.colors.value(QStringLiteral("primary")), 0x80FF0000u);   // #RRGGBBAA becomes 0xAARRGGBB
        QCOMPARE(mine.colors.value(QStringLiteral("surface")), 0xE0192122u);   // not a colour: Default's (#192122E0)
        QCOMPARE(mine.headingFamily, QString());                               // no font named: the player's own
        QVERIFY(QFile::resize(config(), 0)); // empty: broken
        QCOMPARE(folder.current().id, QStringLiteral("default"));
        writeJson(config(), {{QStringLiteral("global"), QStringLiteral("../evil")}});
        QCOMPARE(folder.current().id, QStringLiteral("default"));
    }

    void themesOfTheUserAreNeverReplaced()
    {
        writeJson(QDir(root()).filePath(QStringLiteral("themes/skyrim/theme.json")),
                  {{QStringLiteral("schemaVersion"), 1}, {QStringLiteral("id"), QStringLiteral("skyrim")}, {QStringLiteral("name"), QStringLiteral("My Skyrim")},
                   {QStringLiteral("builtIn"), false}});
        SharedThemeFolder folder(QStringLiteral("tempestplayer"), root(), bundled());
        QVERIFY(folder.choose(QStringLiteral("skyrim")));
        QCOMPARE(readJson(QDir(root()).filePath(QStringLiteral("themes/skyrim/theme.json")))[QStringLiteral("name")].toString(), QStringLiteral("My Skyrim"));
        QVERIFY(!folder.choose(QStringLiteral("not-there")));
    }

    void theLookOfThePlayer()
    {
        SharedThemeFolder folder(QStringLiteral("tempestplayer"), root(), bundled());
        JsonSettingsStore settings(m_dir.filePath(QStringLiteral("settings.json")));
        LookController look(folder, settings);
        QVERIFY(!look.isTempest()); // the player's own look until switched on
        look.setTempest(true);
        QCOMPARE(settings.value(QStringLiteral("look.tempest")).toBool(), true);
        QCOMPARE(look.colors()[QStringLiteral("accent")].toString(), QStringLiteral("#FF00E5FF"));
        QCOMPARE(look.colors().size(), 19);
        QSignalSpy changed(&look, &LookController::changed);
        QVERIFY(look.choose(QStringLiteral("ultrakill")));
        QVERIFY(!changed.isEmpty());
        QCOMPARE(look.themeName(), QStringLiteral("ULTRAKILL"));
        QCOMPARE(look.roundness(), 0);
        QCOMPARE(look.borderWidth(), 2);
        QCOMPARE(look.own(), QStringLiteral("ultrakill"));
        TempestTheme half{.colors = {{QStringLiteral("danger"), 0xFFFF0000u}}};
        QCOMPARE(LookController::playerColors(half)[QStringLiteral("dangerSurface")].toString(), QStringLiteral("#3DFF0000"));
    }
};

QTEST_GUILESS_MAIN(TestThemes)
#include "tst_themes.moc"
