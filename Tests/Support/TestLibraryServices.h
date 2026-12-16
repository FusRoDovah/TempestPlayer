#pragma once

#include "Controllers/LibraryController.h"
#include "MediaFiles.h"
#include "Migrator.h"
#include "SqliteLibraryStore.h"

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

    LibraryController::Services services()
    {
        return {
            .openStore = [path = dir.filePath(QStringLiteral("library.db"))]() -> std::unique_ptr<ILibraryStore> {
                Database database(path);
                migrate(database, builtInMigrations());
                return std::make_unique<SqliteLibraryStore>(path);
            },
            .files = files,
            .watcher = watcher,
            .artworkUrl = [this](const QString &key) { return QUrl::fromLocalFile(artwork.pathFor(key)); },
        };
    }
};

} // namespace tempest
