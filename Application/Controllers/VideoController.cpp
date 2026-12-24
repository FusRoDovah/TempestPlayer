#include "Controllers/VideoController.h"

#include "Playback/YouTubeLink.h"
#include "Services/StoreRunner.h"

#include <QCollator>

#include <algorithm>

namespace tempest {
namespace {

constexpr int kUnfinishedLimit = 12;

/// Sorts texts the way people count: 2 before 10.
auto peopleLess()
{
    QCollator collator;
    collator.setNumericMode(true);
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    return [collator](const QString &a, const QString &b) { return collator.compare(a, b) < 0; };
}

void sortForPeople(QList<VideoItem> &videos)
{
    std::ranges::stable_sort(videos, peopleLess(), &VideoItem::title);
    std::ranges::stable_sort(videos, peopleLess(), folderOf);
}

/// Shows the episodes under the titles that their series have.
void nameEpisodes(QList<VideoItem> &videos, const QHash<QString, QString> &titles)
{
    for (VideoItem &video : videos) {
        if (!video.name.isEpisode())
            continue;
        VideoName shown = video.name;
        shown.title = titles.value(videoTitleKey(shown.title), shown.title);
        video.title = shown.label();
    }
    sortForPeople(videos);
}

} // namespace

VideoController::VideoController(StoreRunner &runner, QObject *parent) : QObject(parent), m_runner(runner)
{
    m_tick.setInterval(1000);
    connect(&m_tick, &QTimer::timeout, this, [this] {
        if (--m_countdown > 0)
            emit upNextChanged();
        else
            playNext();
    });
    connect(&m_opened, &SeriesController::playRequested, this,
            [this](const VideoItem &episode) { open(QUrl::fromLocalFile(episode.path), episode.title); });
    connect(&m_opened, &SeriesController::watchedRequested, this, &VideoController::markWatched);
    reload();
}

void VideoController::setView(View view)
{
    if (view == m_view)
        return;
    m_view = view;
    emit filterChanged();
    applyFilter();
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

void VideoController::openSeries(const QString &seriesId)
{
    const auto series = std::ranges::find(m_series, seriesId, &SeriesItem::id);
    if (series != m_series.cend())
        m_opened.show(*series);
}

void VideoController::reload()
{
    m_runner.query(
        this,
        [](IStore &store) {
            QList<VideoItem> videos = store.library().videos();
            for (VideoItem &video : videos) {
                video.name = readVideoName(video.path);
                if (video.name.kind != VideoName::Kind::Other)
                    video.title = video.name.label();
            }
            sortForPeople(videos);
            return videos;
        },
        [this](const QList<VideoItem> &videos) {
            m_all = videos;
            if (!m_titles.isEmpty())
                nameEpisodes(m_all, m_titles);
            show();
        });
}

void VideoController::setTitles(const QHash<QString, QString> &titles)
{
    if (titles == m_titles)
        return;
    m_titles = titles;
    nameEpisodes(m_all, titles);
    show();
}

void VideoController::show()
{
    m_series = seriesOf(m_all, m_titles);
    m_filmTotal = static_cast<int>(std::ranges::count(m_all, VideoName::Kind::Film, [](const VideoItem &video) { return video.name.kind; }));
    m_opened.refresh(m_series);
    QList<VideoItem> unfinished = m_all;
    unfinished.removeIf([](const VideoItem &video) { return video.positionMs == 0; });
    std::ranges::stable_sort(unfinished, std::ranges::greater(), &VideoItem::lastWatchedMs);
    m_unfinished.setItems(unfinished.first(std::min<qsizetype>(unfinished.size(), kUnfinishedLimit)));
    applyFilter();
    emit changed();
}

bool VideoController::matches(const VideoItem &video, const QStringList &words) const
{
    // The file name too, because it can say more than the title.
    const QString path = video.path.section(u'/', -2);
    const QString text = (video.title + u'\n' + path.left(path.lastIndexOf(u'.'))).normalized(QString::NormalizationForm_KC);
    return std::ranges::all_of(words, [&](const QString &word) { return text.contains(word, Qt::CaseInsensitive); });
}

void VideoController::applyFilter()
{
    const QStringList words = m_searchText.normalized(QString::NormalizationForm_KC).split(u' ', Qt::SkipEmptyParts);
    QList<VideoItem> videos = m_all;
    videos.removeIf([&](const VideoItem &video) {
        if ((m_view == Films && video.name.kind != VideoName::Kind::Film)
            || (m_view == Others && video.name.kind != VideoName::Kind::Other) || m_view == Series)
            return true;
        if ((m_filter == InProgress && video.positionMs == 0) || (m_filter == Watched && !video.watched)
            || (m_filter == Unwatched && (video.watched || video.positionMs > 0)))
            return true;
        return !matches(video, words);
    });
    if (m_view == Films)
        std::ranges::stable_sort(videos, peopleLess(), &VideoItem::title);
    m_videos.setItems(videos);

    QList<SeriesItem> series = m_series;
    series.removeIf([&](const SeriesItem &item) {
        if ((m_filter == InProgress && (!item.isStarted() || item.isFinished())) || (m_filter == Watched && !item.isFinished())
            || (m_filter == Unwatched && item.isStarted()))
            return true;
        return std::ranges::none_of(item.episodes, [&](const VideoItem &video) { return matches(video, words); });
    });
    m_seriesModel.setItems(series);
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

void VideoController::setAutoNext(bool on)
{
    if (on == m_autoNext)
        return;
    m_autoNext = on;
    if (!on)
        setUpNext(std::nullopt);
    emit autoNextChanged();
}

void VideoController::setStreamed(const QUrl &source, const QString &previous, const QString &next)
{
    m_streamed = {.source = source, .previous = previous, .next = next};
    emit currentChanged();
}

void VideoController::setCurrent(const QUrl &source)
{
    const QString path = source.isLocalFile() ? source.toLocalFile() : QString();
    const bool known = std::ranges::any_of(m_all, [&](const VideoItem &video) { return video.path == path; });
    if (m_upNext)
        setUpNext(std::nullopt); // Something else plays now.
    if ((known ? path : QString()) == m_currentPath && source == m_currentSource)
        return;
    m_currentSource = source;
    m_currentPath = known ? path : QString();
    emit currentChanged();
}

QList<VideoItem> VideoController::siblingsOf(const VideoItem &video) const
{
    if (video.name.isEpisode()) {
        const auto series = std::ranges::find(m_series, videoTitleKey(video.name.title), &SeriesItem::id);
        if (series != m_series.cend() && series->episodes.size() > 1) {
            // Not the same episode again in another quality.
            QList<VideoItem> episodes;
            for (const VideoItem &episode : series->episodes) {
                const auto isSame = [&](const VideoItem &other) {
                    return other.name.season == episode.name.season && other.name.episode == episode.name.episode;
                };
                if (episode.path == video.path || (!isSame(video) && std::ranges::none_of(episodes, isSame)))
                    episodes.append(episode);
            }
            return episodes;
        }
    }
    QList<VideoItem> siblings = m_all;
    siblings.removeIf([folder = folderOf(video)](const VideoItem &other) { return folderOf(other) != folder; });
    return siblings;
}

std::optional<VideoItem> VideoController::neighbour(int step) const
{
    const auto current = std::ranges::find(m_all, m_currentPath, &VideoItem::path);
    if (m_currentPath.isEmpty() || current == m_all.cend())
        return std::nullopt;
    const QList<VideoItem> siblings = siblingsOf(*current);
    const qsizetype index = std::ranges::find(siblings, m_currentPath, &VideoItem::path) - siblings.cbegin();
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
    if (isStreaming()) {
        if (!m_streamed.seen)
            return;
        if (m_repeat == RepeatOne) {
            emit streamedRequested(0);
        } else if (m_autoNext && !m_streamed.next.isEmpty()) {
            VideoItem next;
            next.title = m_streamed.next;
            setUpNext(next);
        }
        return;
    }
    if (m_currentPath.isEmpty())
        return;
    const auto current = std::ranges::find(m_all, m_currentPath, &VideoItem::path);
    if (m_repeat == RepeatOne && current != m_all.cend()) {
        emit openRequested(QUrl::fromLocalFile(current->path), 0, current->title);
        return;
    }
    if (!m_autoNext && m_repeat != RepeatFolder)
        return;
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
    if (isStreaming()) {
        if (hasNext())
            emit streamedRequested(+1);
        return;
    }
    if (next)
        open(QUrl::fromLocalFile(next->path), next->title);
}

void VideoController::playPrevious()
{
    setUpNext(std::nullopt);
    if (isStreaming()) {
        if (hasPrevious())
            emit streamedRequested(-1);
        return;
    }
    if (const std::optional<VideoItem> previous = neighbour(-1))
        open(QUrl::fromLocalFile(previous->path), previous->title);
}

void VideoController::cancelUpNext()
{
    setUpNext(std::nullopt);
}

void VideoController::setWatched(const QString &videoId, bool watched)
{
    markWatched({videoId}, watched);
}

void VideoController::markWatched(const QStringList &videoIds, bool watched)
{
    m_runner.write(
        this,
        [videoIds, watched](IStore &store) {
            for (const QString &videoId : videoIds)
                store.user().setWatched(videoId, watched);
            return true;
        },
        [this](bool) { reload(); });
}

} // namespace tempest
