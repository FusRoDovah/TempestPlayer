#include "Controllers/PlaybackController.h"
#include "JsonSettingsStore.h"
#include "Support/FakePlaybackEngine.h"
#include "Support/TestLibraryServices.h"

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
        TestLibraryServices services;
        LibraryController library(services.services());
        connect(&library, &LibraryController::playRequested, &player, &PlaybackController::playTracks);

        QQmlEngine qml;
        QQmlComponent component(&qml, "Tempest.Ui", "Shell");
        QQuickWindow window;
        window.resize(1280, 800);
        std::unique_ptr<QObject> object(component.createWithInitialProperties(
            {{QStringLiteral("player"), QVariant::fromValue(&player)},
             {QStringLiteral("library"), QVariant::fromValue(&library)}}));
        QVERIFY2(object, qPrintable(component.errorString()));
        auto *shell = qobject_cast<QQuickItem *>(object.get());
        QVERIFY(shell);
        shell->setParentItem(window.contentItem());
        shell->setSize(window.size());
        window.show();
        shell->forceActiveFocus();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QCOMPARE(shell->property("page").toString(), QStringLiteral("home"));

        // Every page and view, first without and then with music.
        const auto visitAll = [&] {
            for (const auto *page : {"settings", "music"}) {
                shell->setProperty("page", QLatin1String(page));
                QTest::qWait(50);
            }
            for (const auto view : {LibraryController::Artists, LibraryController::Genres, LibraryController::Tracks,
                                    LibraryController::Albums}) {
                library.setView(view);
                QTest::qWait(100);
            }
        };
        QTRY_VERIFY(library.isReady());
        visitAll();
        library.addFolder(QUrl::fromLocalFile(QStringLiteral(TEMPEST_FIXTURES "/Music")));
        QTRY_VERIFY(library.trackTotal() > 0);
        visitAll();
        QTRY_VERIFY(!library.selection().isEmpty());
        library.play(0);
        QTRY_COMPARE(engine.state(), PlaybackState::Playing);
        QCOMPARE(player.artist(), QStringLiteral("Rimuru"));
        shell->setProperty("page", QStringLiteral("home"));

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
