#pragma once

#include "Controllers/LibraryController.h"
#include "MediaFiles.h"
#include "Services/StoreRunner.h"
#include "SqliteStore.h"

#include <QTemporaryDir>

namespace tempest {

/// A real library in a temporary folder; only the watcher is triggered by hand.
struct TestLibraryServices {
    class Watcher final : public IFolderWatcher {
    public:
        void watch(const QStringList &watched) override { folders = watched; }
        QStringList folders;
    };

    QTemporaryDir dir;
    ArtworkCache artwork{dir.filePath(QStringLiteral("artwork"))};
    MediaFiles files{artwork};
    Watcher watcher;
    StoreRunner runner{[path = dir.filePath(QStringLiteral("library.db"))] { return std::make_unique<SqliteStore>(path); }};

    LibraryController::Services services()
    {
        return {
            .runner = runner,
            .files = files,
            .watcher = watcher,
            .artworkUrl = [this](const QString &key) { return QUrl::fromLocalFile(artwork.pathFor(key)); },
        };
    }
};

} // namespace tempest
