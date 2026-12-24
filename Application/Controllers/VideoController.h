#pragma once

#include "Controllers/SeriesController.h"
#include "Models/VideoSeries.h"

#include <QObject>
#include <QTimer>
#include <QUrl>

namespace tempest {

class StoreRunner;

/// The video library: films, series and folders with their videos, and how
/// far each was watched.
class VideoController : public QObject {
    Q_OBJECT
    Q_PROPERTY(View view READ view WRITE setView NOTIFY filterChanged)
    Q_PROPERTY(Filter filter READ filter WRITE setFilter NOTIFY filterChanged)
    Q_PROPERTY(QString searchText READ searchText WRITE setSearchText NOTIFY filterChanged)
    /// Grouped by folder and sorted the way people count: 2 before 10.
    /// Holds the videos of the view; episodes are only in the Folders view.
    Q_PROPERTY(QAbstractItemModel *videos READ videos CONSTANT)
    /// The series that match the filter and the search.
    Q_PROPERTY(QAbstractItemModel *series READ series CONSTANT)
    Q_PROPERTY(tempest::SeriesController *opened READ opened CONSTANT)
    /// Videos that were started but not finished, the latest first.
    Q_PROPERTY(QAbstractItemModel *unfinished READ unfinished CONSTANT)
    /// Regardless of the filter.
    Q_PROPERTY(int total READ total NOTIFY changed)
    Q_PROPERTY(int seriesTotal READ seriesTotal NOTIFY changed)
    Q_PROPERTY(int filmTotal READ filmTotal NOTIFY changed)
    /// What happens when a video of the library ends.
    Q_PROPERTY(Repeat repeat READ repeat WRITE setRepeat NOTIFY repeatChanged)
    /// The video that starts after the countdown, or empty.
    Q_PROPERTY(QString upNext READ upNext NOTIFY upNextChanged)
    Q_PROPERTY(int countdown READ countdown NOTIFY upNextChanged)
    /// Whether the next video starts by itself when one ends.
    Q_PROPERTY(bool autoNext READ autoNext WRITE setAutoNext NOTIFY autoNextChanged)
    /// Whether the playing video has a neighbour in its series or folder.
    Q_PROPERTY(bool hasNext READ hasNext NOTIFY currentChanged)
    Q_PROPERTY(bool hasPrevious READ hasPrevious NOTIFY currentChanged)

public:
    /// Others are neither films nor episodes.
    enum View { Folders, Series, Films, Others };
    Q_ENUM(View)
    enum Filter { All, InProgress, Unwatched, Watched };
    Q_ENUM(Filter)
    /// After a video, the next of its series or folder follows. Off: stop
    /// after the last. Folder: start again. One: play the video again.
    enum Repeat { RepeatOff, RepeatFolder, RepeatOne };
    Q_ENUM(Repeat)
    static constexpr int kCountdownSeconds = 5;

    /// The runner must outlive the controller.
    explicit VideoController(StoreRunner &runner, QObject *parent = nullptr);

    View view() const { return m_view; }
    Filter filter() const { return m_filter; }
    QString searchText() const { return m_searchText; }
    QAbstractItemModel *videos() { return &m_videos; }
    QAbstractItemModel *series() { return &m_seriesModel; }
    SeriesController *opened() { return &m_opened; }
    QAbstractItemModel *unfinished() { return &m_unfinished; }
    int total() const { return static_cast<int>(m_all.size()); }

    /// Other titles for series, by their ID; the files keep their names.
    void setTitles(const QHash<QString, QString> &titles);
    void setAllWatched(const QStringList &videoIds) { markWatched(videoIds, true); }
    const QList<SeriesItem> &allSeries() const { return m_series; }
    /// Every video of the library, whatever is shown.
    const QList<VideoItem> &allVideos() const { return m_all; }
    int seriesTotal() const { return static_cast<int>(m_series.size()); }
    int filmTotal() const { return m_filmTotal; }

    void setView(View view);
    void setFilter(Filter filter);
    Repeat repeat() const { return m_repeat; }
    void setRepeat(Repeat repeat);
    QString upNext() const { return m_upNext ? m_upNext->title : QString(); }
    int countdown() const { return m_countdown; }
    bool autoNext() const { return m_autoNext; }
    void setAutoNext(bool on);
    bool hasNext() const { return isStreaming() ? !m_streamed.next.isEmpty() : neighbour(+1).has_value(); }
    bool hasPrevious() const { return isStreaming() ? !m_streamed.previous.isEmpty() : neighbour(-1).has_value(); }

    /// This streamed episode is about to play, between these. They are empty
    /// if there are none.
    void setStreamed(const QUrl &source, const QString &previous, const QString &next);
    /// The streamed episode was seen to the end. Without this, its end is taken
    /// for a lost connection and nothing follows.
    void setStreamedSeen() { m_streamed.seen = true; }

    /// The player shows this now; videos of the library get their neighbours.
    void setCurrent(const QUrl &source);
    /// The player reached the end of what it showed.
    void finish();
    void setSearchText(const QString &text);

    Q_INVOKABLE void reload();
    /// Number of listed videos in a folder.
    Q_INVOKABLE int countIn(const QString &folder) const;

    Q_INVOKABLE void openSeries(const QString &seriesId);

    /// Plays a file and continues where it was left, if it is a known video.
    Q_INVOKABLE void open(const QUrl &file, const QString &title = {});
    Q_INVOKABLE void startOver(const QUrl &file, const QString &title) { emit openRequested(file, 0, title); }
    Q_INVOKABLE void setWatched(const QString &videoId, bool watched);
    /// The next or previous of the series or folder; with Folder repeat around.
    Q_INVOKABLE void playNext();
    Q_INVOKABLE void playPrevious();
    Q_INVOKABLE void cancelUpNext();

signals:
    void filterChanged();
    void changed();
    void openRequested(const QUrl &file, qint64 startMs, const QString &title);
    /// A video continues at this position instead of the beginning.
    void resumed(qint64 positionMs);
    /// Another episode of the streamed series: 1 for the next, -1 for the
    /// previous, 0 for the same again.
    void streamedRequested(int step);
    void repeatChanged();
    void autoNextChanged();
    void upNextChanged();
    void currentChanged();

private:
    struct Streamed {
        QUrl source;
        QString previous;
        QString next;
        bool seen = false;
    };

    bool isStreaming() const { return !m_streamed.source.isEmpty() && m_currentSource == m_streamed.source; }
    void show();
    void applyFilter();
    bool matches(const VideoItem &video, const QStringList &words) const;
    void markWatched(const QStringList &videoIds, bool watched);
    /// The videos to play in a row with this one, itself included.
    QList<VideoItem> siblingsOf(const VideoItem &video) const;
    std::optional<VideoItem> neighbour(int step) const;
    void setUpNext(std::optional<VideoItem> video);

    StoreRunner &m_runner;
    View m_view = Folders;
    Filter m_filter = All;
    QString m_searchText;
    QList<VideoItem> m_all;
    QList<SeriesItem> m_series;
    QHash<QString, QString> m_titles;
    int m_filmTotal = 0;
    SeriesListModel m_seriesModel;
    SeriesController m_opened;
    VideoListModel m_videos;
    VideoListModel m_unfinished;
    int m_openRequest = 0;
    Repeat m_repeat = RepeatOff;
    QString m_currentPath; ///< Of the playing video, if it is in the library.
    QUrl m_currentSource;
    Streamed m_streamed;
    bool m_autoNext = true;
    std::optional<VideoItem> m_upNext; ///< Only with a title if it is streamed.
    int m_countdown = 0;
    QTimer m_tick;
};

} // namespace tempest
