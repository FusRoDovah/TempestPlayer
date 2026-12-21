#pragma once

#include "Library/UserTypes.h"
#include "Models/LibraryModels.h"

#include <QObject>
#include <QUrl>

namespace tempest {

class StoreRunner;

class HistoryListModel final : public LibraryListModel<HistoryItem> {
public:
    using LibraryListModel::LibraryListModel;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
};

/// What was played, and what is new, for the history and home screens.
class HistoryController : public QObject {
    Q_OBJECT
    Q_PROPERTY(Filter filter READ filter WRITE setFilter NOTIFY filterChanged)
    Q_PROPERTY(QAbstractItemModel *items READ items CONSTANT)
    Q_PROPERTY(QAbstractItemModel *recentTracks READ recentTracks CONSTANT)
    Q_PROPERTY(QAbstractItemModel *recentAlbums READ recentAlbums CONSTANT)

public:
    enum Filter { All, Music, Videos };
    Q_ENUM(Filter)

    /// The runner must outlive the controller.
    explicit HistoryController(StoreRunner &runner, QObject *parent = nullptr);

    Filter filter() const { return m_filter; }
    void setFilter(Filter filter);
    QAbstractItemModel *items() { return &m_items; }
    QAbstractItemModel *recentTracks() { return &m_recentTracks; }
    QAbstractItemModel *recentAlbums() { return &m_recentAlbums; }

    void reload();

    /// Plays an item of the history again.
    Q_INVOKABLE void play(int row);
    /// Plays the recent tracks, starting with the given one.
    Q_INVOKABLE void playRecent(int row);
    Q_INVOKABLE void remove(int row);
    Q_INVOKABLE void clear();

signals:
    void filterChanged();
    void playRequested(const QList<tempest::TrackItem> &tracks, int index);
    /// Items were removed from the history.
    void historyChanged();
    void openRequested(const QUrl &file);

private:
    StoreRunner &m_runner;
    Filter m_filter = All;
    HistoryListModel m_items;
    TrackListModel m_recentTracks;
    GroupListModel m_recentAlbums;
};

} // namespace tempest
