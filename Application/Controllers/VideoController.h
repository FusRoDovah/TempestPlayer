#pragma once

#include "Models/LibraryModels.h"

#include <QObject>
#include <QTimer>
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
    /// What happens when a video of the library ends.
    Q_PROPERTY(Repeat repeat READ repeat WRITE setRepeat NOTIFY repeatChanged)
    /// The video that starts after the countdown, or empty.
    Q_PROPERTY(QString upNext READ upNext NOTIFY upNextChanged)
    Q_PROPERTY(int countdown READ countdown NOTIFY upNextChanged)
    /// Whether the playing video has a neighbour in its folder.
    Q_PROPERTY(bool hasNext READ hasNext NOTIFY currentChanged)
    Q_PROPERTY(bool hasPrevious READ hasPrevious NOTIFY currentChanged)

public:
    enum Filter { All, InProgress, Unwatched, Watched };
    Q_ENUM(Filter)
    /// After a video, the next of its folder follows. Off: stop after the
    /// last. Folder: start the folder again. One: play the video again.
    enum Repeat { RepeatOff, RepeatFolder, RepeatOne };
    Q_ENUM(Repeat)
    static constexpr int kCountdownSeconds = 5;

    /// The runner must outlive the controller.
    explicit VideoController(StoreRunner &runner, QObject *parent = nullptr);

    Filter filter() const { return m_filter; }
    QString searchText() const { return m_searchText; }
    QAbstractItemModel *videos() { return &m_videos; }
    QAbstractItemModel *unfinished() { return &m_unfinished; }
    int total() const { return static_cast<int>(m_all.size()); }

    void setFilter(Filter filter);
    Repeat repeat() const { return m_repeat; }
    void setRepeat(Repeat repeat);
    QString upNext() const { return m_upNext ? m_upNext->title : QString(); }
    int countdown() const { return m_countdown; }
    bool hasNext() const { return neighbour(+1).has_value(); }
    bool hasPrevious() const { return neighbour(-1).has_value(); }

    /// The player shows this now; videos of the library get their neighbours.
    void setCurrent(const QUrl &source);
    /// The player reached the end of what it showed.
    void finish();
    void setSearchText(const QString &text);

    Q_INVOKABLE void reload();
    /// Number of listed videos in a folder.
    Q_INVOKABLE int countIn(const QString &folder) const;

    /// Plays a file and continues where it was left, if it is a known video.
    Q_INVOKABLE void open(const QUrl &file, const QString &title = {});
    Q_INVOKABLE void startOver(const QUrl &file, const QString &title) { emit openRequested(file, 0, title); }
    Q_INVOKABLE void setWatched(const QString &videoId, bool watched);
    /// The next or previous video of the folder; with Folder repeat around.
    Q_INVOKABLE void playNext();
    Q_INVOKABLE void playPrevious();
    Q_INVOKABLE void cancelUpNext();

signals:
    void filterChanged();
    void changed();
    void openRequested(const QUrl &file, qint64 startMs, const QString &title);
    /// A video continues at this position instead of the beginning.
    void resumed(qint64 positionMs);
    void repeatChanged();
    void upNextChanged();
    void currentChanged();

private:
    void applyFilter();
    std::optional<VideoItem> neighbour(int step) const;
    void setUpNext(std::optional<VideoItem> video);

    StoreRunner &m_runner;
    Filter m_filter = All;
    QString m_searchText;
    QList<VideoItem> m_all;
    VideoListModel m_videos;
    VideoListModel m_unfinished;
    int m_openRequest = 0;
    Repeat m_repeat = RepeatOff;
    QString m_currentPath; ///< Of the playing video, if it is in the library.
    std::optional<VideoItem> m_upNext;
    int m_countdown = 0;
    QTimer m_tick;
};

} // namespace tempest
