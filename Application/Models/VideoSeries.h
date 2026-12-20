#pragma once

#include "Models/LibraryModels.h"

#include <QHash>

namespace tempest {

class VideoListModel final : public LibraryListModel<VideoItem> {
public:
    using LibraryListModel::LibraryListModel;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
};

/// A series, made of the episodes in the library.
struct SeriesItem {
    QString id; ///< The same as long as the title is.
    QString title;     ///< To show.
    QString fileTitle; ///< As the files call it.
    QList<VideoItem> episodes; ///< In the order to watch them. Never empty.

    int seasonCount() const;
    int watchedCount() const;
    bool isStarted() const;  ///< Some of it was watched, or a part of an episode.
    bool isFinished() const; ///< Every episode was watched.
    /// What to watch now: the episode that was left, the one after the last
    /// watched, or the first.
    const VideoItem &nextEpisode() const;
};

/// Sorted by title. Some get another title to show, by their ID. Files of the same episode stay next to each other.
QList<SeriesItem> seriesOf(const QList<VideoItem> &videos, const QHash<QString, QString> &titles = {});

/// The folder a video lies in.
QString folderOf(const VideoItem &video);

class SeriesListModel final : public LibraryListModel<SeriesItem> {
public:
    using LibraryListModel::LibraryListModel;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
};

} // namespace tempest
