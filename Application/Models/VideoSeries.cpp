#include "VideoSeries.h"

#include <QCollator>
#include <QSet>
#include <QUrl>

#include <tuple>

namespace tempest {
namespace {

enum Role {
    IdRole = Qt::UserRole,
    TitleRole,
    FolderRole,
    FolderNameRole,
    SourceRole,
    DetailsRole,
    ArtworkKeyRole,
    DurationRole,
    PositionRole,
    WatchedRole,
    EpisodeRole,
    SeasonCountRole,
    EpisodeCountRole,
    WatchedCountRole,
};

bool isDone(const VideoItem &video)
{
    return video.watched && video.positionMs == 0;
}

bool isTouched(const VideoItem &video)
{
    return video.watched || video.positionMs > 0;
}

/// Specials come last.
std::tuple<bool, int, double> order(const VideoItem &video)
{
    return {video.name.season == 0, video.name.season, video.name.episode};
}

/// The spelling most files use.
QString titleOf(const QList<VideoItem> &episodes)
{
    QHash<QString, int> count;
    QString best;
    for (const VideoItem &video : episodes) {
        if (++count[video.name.title] > count.value(best))
            best = video.name.title;
    }
    return best;
}

} // namespace

QString folderOf(const VideoItem &video)
{
    return video.path.section(u'/', 0, -2);
}

QVariant VideoListModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};
    const VideoItem &video = m_items.at(index.row());
    switch (role) {
    case IdRole: return video.id;
    case TitleRole: return video.title;
    case FolderRole: return folderOf(video);
    case FolderNameRole: return folderOf(video).section(u'/', -1);
    case SourceRole: return QUrl::fromLocalFile(video.path);
    case DetailsRole: return videoQualityText(video.width, video.height, video.codec);
    case ArtworkKeyRole: return video.artworkKey;
    case DurationRole: return video.durationMs;
    case PositionRole: return video.positionMs;
    case WatchedRole: return video.watched;
    case EpisodeRole: return video.name.isEpisode() ? video.name.episodeLabel() : QString();
    }
    return {};
}

QHash<int, QByteArray> VideoListModel::roleNames() const
{
    return {
        {IdRole, "videoId"},
        {TitleRole, "title"},
        {FolderRole, "folder"},
        {FolderNameRole, "folderName"},
        {SourceRole, "source"},
        {DetailsRole, "details"},
        {ArtworkKeyRole, "artworkKey"},
        {DurationRole, "durationMs"},
        {PositionRole, "positionMs"},
        {WatchedRole, "watched"},
        {EpisodeRole, "episode"},
    };
}

int SeriesItem::seasonCount() const
{
    QSet<int> seasons;
    for (const VideoItem &video : episodes)
        seasons.insert(video.name.season);
    return static_cast<int>(seasons.size());
}

int SeriesItem::watchedCount() const
{
    return static_cast<int>(std::ranges::count_if(episodes, isDone));
}

bool SeriesItem::isStarted() const
{
    return std::ranges::any_of(episodes, isTouched);
}

bool SeriesItem::isFinished() const
{
    return std::ranges::all_of(episodes, isDone);
}

const VideoItem &SeriesItem::nextEpisode() const
{
    auto last = episodes.cend();
    for (auto it = episodes.cbegin(); it != episodes.cend(); ++it) {
        // A whole season can be marked as watched at once; then its end counts.
        if (isTouched(*it) && (last == episodes.cend() || it->lastWatchedMs >= last->lastWatchedMs))
            last = it;
    }
    if (last == episodes.cend())
        return episodes.constFirst();
    const auto open = std::find_if_not(last, episodes.cend(), isDone);
    if (open != episodes.cend())
        return *open;
    const auto skipped = std::ranges::find_if_not(episodes, isDone);
    return skipped != episodes.cend() ? *skipped : episodes.constFirst();
}

QList<SeriesItem> seriesOf(const QList<VideoItem> &videos, const QHash<QString, QString> &titles)
{
    QList<SeriesItem> result;
    QHash<QString, qsizetype> known;
    for (const VideoItem &video : videos) {
        if (!video.name.isEpisode())
            continue;
        const QString key = videoTitleKey(video.name.title);
        const auto at = known.constFind(key);
        if (at != known.cend()) {
            result[*at].episodes.append(video);
        } else {
            known.insert(key, result.size());
            result.append({.id = key, .title = {}, .fileTitle = {}, .episodes = {video}});
        }
    }
    for (SeriesItem &series : result) {
        std::ranges::stable_sort(series.episodes, {}, order);
        series.fileTitle = titleOf(series.episodes);
        series.title = titles.value(series.id, series.fileTitle);
    }
    QCollator collator;
    collator.setNumericMode(true);
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    std::ranges::stable_sort(result, [&](const SeriesItem &a, const SeriesItem &b) {
        return collator.compare(a.title, b.title) < 0;
    });
    return result;
}

QVariant SeriesListModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};
    const SeriesItem &series = m_items.at(index.row());
    switch (role) {
    case IdRole: return series.id;
    case TitleRole: return series.title;
    case ArtworkKeyRole: return series.episodes.constFirst().artworkKey;
    case SeasonCountRole: return series.seasonCount();
    case EpisodeCountRole: return static_cast<int>(series.episodes.size());
    case WatchedCountRole: return series.watchedCount();
    }
    return {};
}

QHash<int, QByteArray> SeriesListModel::roleNames() const
{
    return {
        {IdRole, "seriesId"},
        {TitleRole, "title"},
        {ArtworkKeyRole, "artworkKey"},
        {SeasonCountRole, "seasonCount"},
        {EpisodeCountRole, "episodeCount"},
        {WatchedCountRole, "watchedCount"},
    };
}

} // namespace tempest
