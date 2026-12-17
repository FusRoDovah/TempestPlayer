#include "Controllers/VideoController.h"

#include "Services/StoreRunner.h"

#include <QCollator>

#include <algorithm>

namespace tempest {
namespace {

constexpr int kUnfinishedLimit = 12;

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
};

QString folderOf(const VideoItem &video)
{
    return video.path.section(u'/', 0, -2);
}

/// For example "1080p HEVC".
QString detailsOf(const VideoItem &video)
{
    static const QHash<QString, QString> codecs{
        {QStringLiteral("h264"), QStringLiteral("H.264")},
        {QStringLiteral("mpeg4"), QStringLiteral("MPEG-4")},
        {QStringLiteral("mpeg2video"), QStringLiteral("MPEG-2")},
    };
    QStringList details;
    if (video.height > 0) {
        // Films are often cropped, so the width says more than the height.
        const int lines = video.width >= 3800 ? 2160 : video.width >= 2500 ? 1440 : video.width >= 1900 ? 1080
                        : video.width >= 1260 ? 720 : video.height;
        details << QStringLiteral("%1p").arg(std::max(lines, std::min(video.height, 2160)));
    }
    if (!video.codec.isEmpty())
        details << codecs.value(video.codec, video.codec.toUpper());
    return details.join(u' ');
}

void sortForPeople(QList<VideoItem> &videos)
{
    QCollator collator;
    collator.setNumericMode(true);
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    std::ranges::stable_sort(videos, [&](const VideoItem &a, const VideoItem &b) {
        const int folders = collator.compare(folderOf(a), folderOf(b));
        return folders != 0 ? folders < 0 : collator.compare(a.title, b.title) < 0;
    });
}

} // namespace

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
    case DetailsRole: return detailsOf(video);
    case ArtworkKeyRole: return video.artworkKey;
    case DurationRole: return video.durationMs;
    case PositionRole: return video.positionMs;
    case WatchedRole: return video.watched;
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
    };
}

VideoController::VideoController(StoreRunner &runner, QObject *parent) : QObject(parent), m_runner(runner)
{
    reload();
}

void VideoController::setFilter(Filter filter)
{
    if (filter == m_filter)
        return;
    m_filter = filter;
    emit filterChanged();
    applyFilter();
}

void VideoController::setSearchText(const QString &text)
{
    if (text == m_searchText)
        return;
    m_searchText = text;
    emit filterChanged();
    applyFilter();
}

void VideoController::reload()
{
    m_runner.query(
        this,
        [](IStore &store) {
            QList<VideoItem> videos = store.library().videos();
            sortForPeople(videos);
            return videos;
        },
        [this](const QList<VideoItem> &videos) {
            m_all = videos;
            QList<VideoItem> unfinished = videos;
            unfinished.removeIf([](const VideoItem &video) { return video.positionMs == 0; });
            std::ranges::stable_sort(unfinished, std::ranges::greater(), &VideoItem::lastWatchedMs);
            m_unfinished.setItems(unfinished.first(std::min<qsizetype>(unfinished.size(), kUnfinishedLimit)));
            applyFilter();
            emit changed();
        });
}

void VideoController::applyFilter()
{
    const QStringList words = m_searchText.normalized(QString::NormalizationForm_KC).split(u' ', Qt::SkipEmptyParts);
    QList<VideoItem> videos = m_all;
    videos.removeIf([&](const VideoItem &video) {
        if ((m_filter == InProgress && video.positionMs == 0) || (m_filter == Watched && !video.watched)
            || (m_filter == Unwatched && (video.watched || video.positionMs > 0)))
            return true;
        const QString text =
            (video.title + u'\n' + folderOf(video).section(u'/', -1)).normalized(QString::NormalizationForm_KC);
        return !std::ranges::all_of(words, [&](const QString &word) { return text.contains(word, Qt::CaseInsensitive); });
    });
    m_videos.setItems(videos);
}

int VideoController::countIn(const QString &folder) const
{
    return static_cast<int>(std::ranges::count(m_videos.items(), folder, folderOf));
}

void VideoController::open(const QUrl &file, const QString &title)
{
    const int request = ++m_openRequest;
    if (!file.isLocalFile()) {
        emit openRequested(file, 0, title);
        return;
    }
    m_runner.query(
        this,
        [path = file.toLocalFile()](IStore &store) { return store.user().videoProgress(path); },
        [this, request, file, title](const VideoProgress &progress) {
            if (request != m_openRequest)
                return; // Something else was opened in the meantime.
            emit openRequested(file, progress.positionMs, title);
            if (progress.positionMs > 0)
                emit resumed(progress.positionMs);
        });
}

void VideoController::setWatched(const QString &videoId, bool watched)
{
    m_runner.write(
        this,
        [videoId, watched](IStore &store) {
            store.user().setWatched(videoId, watched);
            return true;
        },
        [this](bool) { reload(); });
}

} // namespace tempest
