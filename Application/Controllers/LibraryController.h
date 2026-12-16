#pragma once

#include "Library/IFolderWatcher.h"
#include "Library/ILibraryStore.h"
#include "Library/IMediaFiles.h"
#include "Models/LibraryModels.h"

#include <QElapsedTimer>
#include <QThreadPool>
#include <QTimer>
#include <QUrl>
#include <QVariantMap>

#include <atomic>
#include <stop_token>

namespace tempest {

struct ScanResult;

/// The music library as the user interface sees it. Scans and queries run on
/// background threads; every property and signal belongs to the UI thread.
class LibraryController : public QObject {
    Q_OBJECT
    Q_PROPERTY(View view READ view WRITE setView NOTIFY viewChanged)
    Q_PROPERTY(QString searchText READ searchText WRITE setSearchText NOTIFY filterChanged)
    /// A codec such as "FLAC", or empty for all formats.
    Q_PROPERTY(QString format READ format WRITE setFormat NOTIFY filterChanged)
    Q_PROPERTY(QVariantList formats READ formats NOTIFY formatsChanged)
    Q_PROPERTY(int trackTotal READ trackTotal NOTIFY formatsChanged)
    Q_PROPERTY(QAbstractItemModel *groups READ groups CONSTANT)
    /// The selected group's tracks, or all matching tracks in the Tracks view.
    Q_PROPERTY(QAbstractItemModel *tracks READ tracks CONSTANT)
    /// The selected album, artist or genre; empty if there is none.
    Q_PROPERTY(QVariantMap selection READ selection NOTIFY selectionChanged)
    Q_PROPERTY(QVariantList folders READ folders NOTIFY foldersChanged)
    Q_PROPERTY(bool ready READ isReady NOTIFY readyChanged)
    Q_PROPERTY(bool scanning READ isScanning NOTIFY scanChanged)
    Q_PROPERTY(int scanDone READ scanDone NOTIFY scanChanged)
    Q_PROPERTY(int scanTotal READ scanTotal NOTIFY scanChanged)
    Q_PROPERTY(int unreadableFiles READ unreadableFiles NOTIFY scanChanged)
    Q_PROPERTY(QString errorText READ errorText NOTIFY errorTextChanged)

public:
    enum View { Artists, Albums, Genres, Tracks };
    Q_ENUM(View)

    struct Services {
        /// Opens the database. Called from background threads, once for each.
        std::function<std::unique_ptr<ILibraryStore>()> openStore;
        IMediaFiles &files;
        IFolderWatcher &watcher;
        std::function<QUrl(const QString &key)> artworkUrl;
    };

    /// The services must outlive the controller.
    explicit LibraryController(Services services, QObject *parent = nullptr);
    ~LibraryController() override;

    View view() const { return m_view; }
    QString searchText() const { return m_filter.text; }
    QString format() const { return m_filter.codec; }
    QVariantList formats() const { return m_formats; }
    int trackTotal() const { return m_trackTotal; }
    QAbstractItemModel *groups() { return &m_groups; }
    QAbstractItemModel *tracks() { return &m_tracks; }
    QVariantMap selection() const;
    QVariantList folders() const;
    /// False until the library was read for the first time.
    bool isReady() const { return m_ready; }
    bool isScanning() const { return m_scanning; }
    int scanDone() const { return m_scanDone; }
    int scanTotal() const { return m_scanTotal; }
    int unreadableFiles() const { return m_unreadableFiles; }
    QString errorText() const { return m_errorText; }

    void setView(View view);
    void setSearchText(const QString &text);
    void setFormat(const QString &format);

    Q_INVOKABLE void select(const QString &groupId);
    /// Plays the listed tracks, starting with the given row.
    Q_INVOKABLE void play(int row);
    Q_INVOKABLE void addFolder(const QUrl &folder);
    Q_INVOKABLE void removeFolder(const QString &folderId);
    Q_INVOKABLE void rescan();
    Q_INVOKABLE QUrl artworkUrl(const QString &key) const;

signals:
    void viewChanged();
    void filterChanged();
    void formatsChanged();
    void selectionChanged();
    void foldersChanged();
    void readyChanged();
    void scanChanged();
    void errorTextChanged();
    void playRequested(const QList<tempest::TrackItem> &tracks, int index);

private:
    using StoreTask = std::function<void(ILibraryStore &)>;
    void runWrite(StoreTask task);
    void runQuery(StoreTask task);
    void run(QThreadPool &pool, std::unique_ptr<ILibraryStore> &store, StoreTask task);
    /// Runs the function on the UI thread.
    void post(std::function<void()> function);

    void reload();
    void reloadGroups();
    void reloadTracks();
    void changeFolders(StoreTask change);
    void setFolders(const QList<LibraryFolder> &folders);
    void startScan();
    void finishScan(const ScanResult &result);
    void fail(const QString &reason);
    std::optional<GroupKind> groupKind() const;

    Services m_services;
    GroupListModel m_groups;
    TrackListModel m_tracks;
    View m_view = Albums;
    LibraryFilter m_filter;
    QString m_selectedId;
    QVariantList m_formats;
    int m_trackTotal = 0;
    QList<LibraryFolder> m_folders;
    QStringList m_unavailableFolders;
    QString m_errorText;
    bool m_ready = false;

    bool m_scanning = false;
    bool m_scanAgain = false;
    int m_scanDone = 0;
    int m_scanTotal = 0;
    int m_unreadableFiles = 0;
    std::stop_source m_stopScan;
    QTimer m_searchDelay;
    QTimer m_changeDelay;
    QTimer m_regularScan;

    // Newer requests make older ones that still wait pointless.
    std::atomic<int> m_groupsRequest = 0;
    std::atomic<int> m_tracksRequest = 0;

    // Each pool has one thread and is the only user of its store.
    std::unique_ptr<ILibraryStore> m_writeStore;
    std::unique_ptr<ILibraryStore> m_queryStore;
    QThreadPool m_writer;
    QThreadPool m_reader;
};

} // namespace tempest
