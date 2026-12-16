#include "Controllers/PlaybackController.h"
#include "JsonSettingsStore.h"
#include "Support/FakePlaybackEngine.h"

#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTest>

using namespace tempest;

// Loads the real interface with a fake engine. Any QML warning is a failure.
class TestShell : public QObject {
    Q_OBJECT
private slots:
    void init() { QTest::failOnWarning(); }

    void loadsAndReactsToPlayback()
    {
        FakePlaybackEngine engine;
        JsonSettingsStore settings{QString()};
        PlaybackController player(engine, settings);

        QQmlEngine qml;
        QQmlComponent component(&qml, "Tempest.Ui", "Shell");
        QQuickWindow window;
        window.resize(1280, 800);
        std::unique_ptr<QObject> object(component.createWithInitialProperties(
            {{QStringLiteral("player"), QVariant::fromValue(&player)}}));
        QVERIFY2(object, qPrintable(component.errorString()));
        auto *shell = qobject_cast<QQuickItem *>(object.get());
        QVERIFY(shell);
        shell->setParentItem(window.contentItem());
        shell->setSize(window.size());
        window.show();
        shell->forceActiveFocus();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QCOMPARE(shell->property("page").toString(), QStringLiteral("home"));

        player.open(QUrl::fromLocalFile(QCoreApplication::applicationFilePath()));
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);
        QCOMPARE(shell->property("page").toString(), QStringLiteral("home"));
        QTest::keyClick(&window, Qt::Key_Space);
        QCOMPARE(engine.state(), PlaybackState::Paused);

        engine.setHasVideo(true);
        QCOMPARE(shell->property("page").toString(), QStringLiteral("video"));
        QTest::keyClick(&window, Qt::Key_Right);
        QCOMPARE(engine.positionMs(), 5000);
        QTest::qWait(300); // Let animations and bindings settle.
    }
};

QTEST_MAIN(TestShell)
#include "tst_shell.moc"
