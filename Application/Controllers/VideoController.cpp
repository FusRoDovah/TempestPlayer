#include "Controllers/VideoController.h"

#include "Playback/YouTubeLink.h"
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
    case DetailsRole: return videoQualityText(video.width, video.height, video.codec);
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
    m_tick.setInterval(1000);
    connect(&m_tick, &QTimer::timeout, this, [this] {
        if (--m_countdown > 0)
            emit upNextChanged();
        else
            playNext();
    });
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
    const std::optional<YouTubeLink> youTube = YouTubeLink::parse(file);
    if (!file.isLocalFile() && (!youTube || youTube->startMs > 0)) {
        emit openRequested(file, 0, title);
        return;
    }
    m_runner.query(
        this,
        [path = youTube ? youTube->address().toString() : file.toLocalFile()](IStore &store) { return store.user().videoProgress(path); },
        [this, request, file, title](const VideoProgress &progress) {
            if (request != m_openRequest)
                return; // Something else was opened in the meantime.
            emit openRequested(file, progress.positionMs, title);
            if (progress.positionMs > 0)
                emit resumed(progress.positionMs);
        });
}

void VideoController::setRepeat(Repeat repeat)
{
    if (repeat == m_repeat)
        return;
    m_repeat = repeat;
    emit repeatChanged();
    emit currentChanged();
}

void VideoController::setCurrent(const QUrl &source)
{
    const QString path = source.isLocalFile() ? source.toLocalFile() : QString();
    const bool known = std::ranges::any_of(m_all, [&](const VideoItem &video) { return video.path == path; });
    if (m_upNext)
        setUpNext(std::nullopt); // Something else plays now.
    if ((known ? path : QString()) == m_currentPath)
        return;
    m_currentPath = known ? path : QString();
    emit currentChanged();
}

std::optional<VideoItem> VideoController::neighbour(int step) const
{
    const auto current = std::ranges::find(m_all, m_currentPath, &VideoItem::path);
    if (m_currentPath.isEmpty() || current == m_all.cend())
        return std::nullopt;
    const QString folder = folderOf(*current);
    QList<VideoItem> siblings;
    qsizetype index = 0;
    for (const VideoItem &video : m_all) {
        if (folderOf(video) != folder)
            continue;
        if (video.path == m_currentPath)
            index = siblings.size();
        siblings.append(video);
    }
    qsizetype next = index + step;
    if (next < 0 || next >= siblings.size()) {
        if (m_repeat != RepeatFolder || siblings.size() < 2)
            return std::nullopt;
        next = (next + siblings.size()) % siblings.size();
    }
    return siblings.at(next);
}

void VideoController::finish()
{
    if (m_currentPath.isEmpty())
        return;
    const auto current = std::ranges::find(m_all, m_currentPath, &VideoItem::path);
    if (m_repeat == RepeatOne && current != m_all.cend()) {
        emit openRequested(QUrl::fromLocalFile(current->path), 0, current->title);
        return;
    }
    // A short pause, to see the end and to change one's mind.
    setUpNext(neighbour(+1));
}

void VideoController::setUpNext(std::optional<VideoItem> video)
{
    m_upNext = std::move(video);
    m_countdown = m_upNext ? kCountdownSeconds : 0;
    if (m_upNext)
        m_tick.start();
    else
        m_tick.stop();
    emit upNextChanged();
}

void VideoController::playNext()
{
    std::optional<VideoItem> next = m_upNext ? m_upNext : neighbour(+1);
    setUpNext(std::nullopt);
    if (next)
        open(QUrl::fromLocalFile(next->path), next->title);
}

void VideoController::playPrevious()
{
    setUpNext(std::nullopt);
    if (const std::optional<VideoItem> previous = neighbour(-1))
        open(QUrl::fromLocalFile(previous->path), previous->title);
}

void VideoController::cancelUpNext()
{
    setUpNext(std::nullopt);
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
