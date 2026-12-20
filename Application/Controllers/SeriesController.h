#pragma once

#include "Models/VideoSeries.h"

#include <QObject>

#include <optional>

namespace tempest {

/// The series that is open in the video library, one season at a time.
class SeriesController : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool isOpen READ isOpen NOTIFY changed)
    Q_PROPERTY(QString title READ title NOTIFY changed)
    Q_PROPERTY(QString artworkKey READ artworkKey NOTIFY changed)
    Q_PROPERTY(int episodeCount READ episodeCount NOTIFY changed)
    Q_PROPERTY(int watchedCount READ watchedCount NOTIFY changed)
    /// Numbers; 0 stands for specials.
    Q_PROPERTY(QList<int> seasons READ seasons NOTIFY changed)
    Q_PROPERTY(int season READ season WRITE setSeason NOTIFY changed)
    Q_PROPERTY(bool seasonWatched READ seasonWatched NOTIFY changed)
    /// Of the season.
    Q_PROPERTY(QAbstractItemModel *episodes READ episodes CONSTANT)
    /// What playNext() plays, such as "S1 E14", and whether it was started.
    Q_PROPERTY(QString nextLabel READ nextLabel NOTIFY changed)
    Q_PROPERTY(bool nextIsStarted READ nextIsStarted NOTIFY changed)

public:
    using QObject::QObject;

    const std::optional<SeriesItem> &current() const { return m_series; }
    bool isOpen() const { return m_series.has_value(); }
    QString title() const { return m_series ? m_series->title : QString(); }
    QString artworkKey() const { return m_series ? m_series->episodes.constFirst().artworkKey : QString(); }
    int episodeCount() const { return m_series ? static_cast<int>(m_series->episodes.size()) : 0; }
    int watchedCount() const { return m_series ? m_series->watchedCount() : 0; }
    QList<int> seasons() const;
    int season() const { return m_season; }
    void setSeason(int season);
    bool seasonWatched() const;
    QAbstractItemModel *episodes() { return &m_episodes; }
    QString nextLabel() const;
    bool nextIsStarted() const { return m_series && m_series->nextEpisode().positionMs > 0; }

    /// Opens a series at the season of its next episode.
    void show(const SeriesItem &series);
    /// The library was read again. Closes if the series is gone.
    void refresh(const QList<SeriesItem> &all);

    Q_INVOKABLE void close();
    Q_INVOKABLE void playNext();
    Q_INVOKABLE void setSeasonWatched(bool watched);

signals:
    void changed();
    void playRequested(const tempest::VideoItem &episode);
    void watchedRequested(const QStringList &videoIds, bool watched);

private:
    void update();

    std::optional<SeriesItem> m_series;
    int m_season = 1;
    VideoListModel m_episodes;
};

} // namespace tempest
