#pragma once

#include "Models/LibraryModels.h"

#include <QObject>
#include <QUrl>

namespace tempest {

class StoreRunner;

class VideoListModel final : public LibraryListModel<VideoItem> {
public:
    using LibraryListModel::LibraryListModel;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
};

/// The video library: folders with their videos, and how far each was watched.
class VideoController : public QObject {
    Q_OBJECT
    Q_PROPERTY(Filter filter READ filter WRITE setFilter NOTIFY filterChanged)
    Q_PROPERTY(QString searchText READ searchText WRITE setSearchText NOTIFY filterChanged)
    /// Grouped by folder and sorted the way people count: 2 before 10.
    Q_PROPERTY(QAbstractItemModel *videos READ videos CONSTANT)
    /// Videos that were started but not finished, the latest first.
    Q_PROPERTY(QAbstractItemModel *unfinished READ unfinished CONSTANT)
    /// Regardless of the filter.
    Q_PROPERTY(int total READ total NOTIFY changed)

public:
    enum Filter { All, InProgress, Unwatched, Watched };
    Q_ENUM(Filter)

    /// The runner must outlive the controller.
    explicit VideoController(StoreRunner &runner, QObject *parent = nullptr);

    Filter filter() const { return m_filter; }
    QString searchText() const { return m_searchText; }
    QAbstractItemModel *videos() { return &m_videos; }
    QAbstractItemModel *unfinished() { return &m_unfinished; }
    int total() const { return static_cast<int>(m_all.size()); }

    void setFilter(Filter filter);
    void setSearchText(const QString &text);

    Q_INVOKABLE void reload();
    /// Number of listed videos in a folder.
    Q_INVOKABLE int countIn(const QString &folder) const;

    /// Plays a file and continues where it was left, if it is a known video.
    Q_INVOKABLE void open(const QUrl &file, const QString &title = {});
    Q_INVOKABLE void startOver(const QUrl &file, const QString &title) { emit openRequested(file, 0, title); }
    Q_INVOKABLE void setWatched(const QString &videoId, bool watched);

signals:
    void filterChanged();
    void changed();
    void openRequested(const QUrl &file, qint64 startMs, const QString &title);
    /// A video continues at this position instead of the beginning.
    void resumed(qint64 positionMs);

private:
    void applyFilter();

    StoreRunner &m_runner;
    Filter m_filter = All;
    QString m_searchText;
    QList<VideoItem> m_all;
    VideoListModel m_videos;
    VideoListModel m_unfinished;
    int m_openRequest = 0;
};

} // namespace tempest
