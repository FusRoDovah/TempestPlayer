#pragma once

#include "Library/IFolderWatcher.h"
#include "Library/ILibraryStore.h"
#include "Library/IMediaFiles.h"
#include "Library/IVideoFiles.h"
#include "Settings/ISettingsStore.h"
#include "Models/LibraryModels.h"

#include <QTimer>
#include <QUrl>
#include <QVariantMap>

#include <atomic>
#include <stop_token>

namespace tempest {

struct ScanResult;
class StoreRunner;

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
    /// How large the album, artist and genre cards are; 1 is the normal size.
    Q_PROPERTY(double zoom READ zoom WRITE setZoom NOTIFY zoomChanged)

public:
    enum View { Artists, Albums, Genres, Tracks };
    Q_ENUM(View)

    struct Services {
        StoreRunner &runner;
        IMediaFiles &files;
        IFolderWatcher &watcher;
        std::function<QUrl(const QString &key)> artworkUrl;
        IVideoFiles *videos = nullptr; ///< Without it, videos are ignored.
        ISettingsStore *settings = nullptr; ///< Keeps the card size.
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
    /// Switches to the albums and selects one.
    Q_INVOKABLE void showAlbum(const QString &albumId);
    /// Plays the listed tracks from the given row, or all of them with -1.
    Q_INVOKABLE void play(int row);
    Q_INVOKABLE void addFolder(const QUrl &folder);
    Q_INVOKABLE void removeFolder(const QString &folderId);
    Q_INVOKABLE void rescan();
    /// The ID of the listed track, or of all if the row is -1.
    Q_INVOKABLE QStringList trackIds(int row = -1) const;
    Q_INVOKABLE QUrl artworkUrl(const QString &key) const;
    double zoom() const { return m_zoom; }
    void setZoom(double zoom);
    static constexpr double kSmallest = 0.5;
    static constexpr double kLargest = 2.0;

signals:
    void zoomChanged();
    void viewChanged();
    void filterChanged();
    void formatsChanged();
    void selectionChanged();
    void foldersChanged();
    void readyChanged();
    void scanChanged();
    void errorTextChanged();
    /// Tracks or videos may have appeared, changed or disappeared.
    void libraryChanged();
    void playRequested(const QList<tempest::TrackItem> &tracks, int index);

private:
    void reload();
    void reloadGroups();
    void reloadTracks();
    void changeFolders(std::function<void(ILibraryStore &)> change);
    void setFolders(const QList<LibraryFolder> &folders);
    void startScan();
    void finishScan(const ScanResult &result);
    void fail(const QString &reason);
    std::optional<GroupKind> groupKind() const;

    Services m_services;
    double m_zoom = 1.0;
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
    std::shared_ptr<std::atomic<int>> m_groupsRequest = std::make_shared<std::atomic<int>>(0);
    std::shared_ptr<std::atomic<int>> m_tracksRequest = std::make_shared<std::atomic<int>>(0);
};

} // namespace tempest
