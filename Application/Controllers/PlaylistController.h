#pragma once

#include "Library/IUserStore.h"
#include "Models/LibraryModels.h"

#include <QObject>
#include <QSet>
#include <QUrl>

#include <functional>

namespace tempest {

class StoreRunner;

class PlaylistListModel final : public LibraryListModel<PlaylistItem> {
public:
    using LibraryListModel::LibraryListModel;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
};

/// Playlists and favorites. One of them can be open, which lists its tracks.
class PlaylistController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QAbstractItemModel *playlists READ playlists CONSTANT)
    Q_PROPERTY(int favoriteCount READ favoriteCount NOTIFY favoritesChanged)
    /// Changes with the favorites, so that bindings can depend on it.
    Q_PROPERTY(int favoritesRevision READ favoritesRevision NOTIFY favoritesChanged)
    /// Empty if none is open, or "favorites".
    Q_PROPERTY(QString openId READ openId NOTIFY openChanged)
    Q_PROPERTY(QString openName READ openName NOTIFY openChanged)
    Q_PROPERTY(QAbstractItemModel *tracks READ tracks CONSTANT)
    /// Playlists that TempestDL downloaded into folders of their own. They
    /// follow the folders and cannot be changed here.
    Q_PROPERTY(QAbstractItemModel *folderPlaylists READ folderPlaylists CONSTANT)
    Q_PROPERTY(bool openIsFolder READ openIsFolder NOTIFY openChanged)

public:
    /// The runner must outlive the controller.
    explicit PlaylistController(StoreRunner &runner, QObject *parent = nullptr);

    QAbstractItemModel *playlists() { return &m_playlists; }
    int favoriteCount() const { return static_cast<int>(m_favorites.size()); }
    int favoritesRevision() const { return m_favoritesRevision; }
    QString openId() const { return m_openId; }
    QString openName() const;
    QAbstractItemModel *tracks() { return &m_tracks; }
    QAbstractItemModel *folderPlaylists() { return &m_folderPlaylists; }
    bool openIsFolder() const { return m_openId.startsWith(u"folder:"); }

    void reload();

    Q_INVOKABLE void create(const QString &name, const QStringList &trackIds = {});
    Q_INVOKABLE void rename(const QString &playlistId, const QString &name);
    Q_INVOKABLE void remove(const QString &playlistId);
    Q_INVOKABLE void move(int from, int to);
    Q_INVOKABLE void addTracks(const QString &playlistId, const QStringList &trackIds);

    Q_INVOKABLE bool isFavorite(const QString &trackId) const { return m_favorites.contains(trackId); }
    Q_INVOKABLE void setFavorite(const QString &trackId, bool favorite);

    Q_INVOKABLE void open(const QString &playlistId);
    Q_INVOKABLE void close() { open({}); }
    /// These work on the rows of the open playlist.
    Q_INVOKABLE void play(int row);
    Q_INVOKABLE void removeRow(int row);
    Q_INVOKABLE void moveRow(int from, int to);
    Q_INVOKABLE QString trackId(int row) const;
    Q_INVOKABLE void exportTo(const QUrl &file);

    /// Creates a playlist from the files of an M3U file that are in the library.
    Q_INVOKABLE void importFrom(const QUrl &file);
    /// Adds library tracks to the play queue.
    Q_INVOKABLE void enqueue(const QStringList &trackIds, bool next);

signals:
    void favoritesChanged();
    void openChanged();
    /// A short message for the user.
    void notice(const QString &text);
    void playRequested(const QList<tempest::TrackItem> &tracks, int index);
    void enqueueRequested(const QList<tempest::TrackItem> &tracks, bool next);

private:
    void change(std::function<void(IUserStore &)> change);
    void reloadOpen();

    StoreRunner &m_runner;
    PlaylistListModel m_playlists;
    PlaylistListModel m_folderPlaylists;
    QHash<QString, QList<TrackItem>> m_folderTracks;
    TrackListModel m_tracks;
    QStringList m_entryIds; ///< One for each track; empty for the favorites.
    QSet<QString> m_favorites;
    int m_favoritesRevision = 0;
    QString m_openId;
};

} // namespace tempest
