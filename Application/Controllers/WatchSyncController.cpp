#include "Controllers/WatchSyncController.h"

#include "Anime/EpisodeLabel.h"
#include "Controllers/VideoController.h"
#include "Library/VideoName.h"

namespace tempest {
namespace {

const QString kEnabledKey = QStringLiteral("watch.sync");

QStringList sorted(const QSet<QString> &set)
{
    QStringList list = set.values();
    list.sort();
    return list;
}

} // namespace

WatchSyncController::WatchSyncController(VideoController &videos, ISettingsStore &settings, IWatchTracker &tracker, QObject *parent)
    : QObject(parent), m_videos(videos), m_settings(settings), m_tracker(tracker),
      m_enabled(settings.value(kEnabledKey, false).toBool())
{
    connect(&videos, &VideoController::changed, this, [this] {
        m_ready = true;
        sync();
    });
    connect(&tracker, &IWatchTracker::watchedChanged, this, &WatchSyncController::sync);
    if (m_enabled)
        connectTracker();
}

void WatchSyncController::setEnabled(bool enabled)
{
    if (enabled == m_enabled)
        return;
    m_enabled = enabled;
    m_settings.setValue(kEnabledKey, enabled);
    if (enabled)
        connectTracker();
    else
        m_tracker.setConnected(false);
    emit changed();
    sync();
}

void WatchSyncController::connectTracker()
{
    m_told = m_tracker.state();
    m_first = !m_told.known;
    m_tracker.setConnected(true);
}

void WatchSyncController::addFinished(const QString &path)
{
    if (!m_enabled || readVideoName(path).kind == VideoName::Kind::Other)
        return;
    m_tracker.send({{.path = path, .series = {}, .season = 0, .number = 0, .finished = true}}, QDateTime::currentDateTimeUtc());
    if (!m_told.sent.contains(path))
        m_told.sent.append(path); // Not again when it is marked as watched.
}

void WatchSyncController::addStreamed(const StreamedEpisode &episode)
{
    if (!m_enabled || episode.number <= 0 || episode.series.trimmed().isEmpty())
        return;
    m_tracker.send({{.path = {}, .series = withoutDubNote(episode.series), .season = episode.season, .number = episode.number, .finished = true}},
                   QDateTime::currentDateTimeUtc());
}

void WatchSyncController::sync()
{
    if (!m_enabled || !m_ready || !m_tracker.isInstalled())
        return;
    const QList<VideoItem> &all = m_videos.allVideos();
    QSet<QString> videos;
    QSet<QString> watched;
    for (const VideoItem &video : all) {
        videos.insert(video.path);
        if (video.watched)
            watched.insert(video.path);
    }

    // What the tracker counts as watched, if it did not say so before.
    const QStringList saidThere = m_tracker.watched();
    const QSet<QString> there(saidThere.cbegin(), saidThere.cend());
    const QSet<QString> taken(m_told.taken.cbegin(), m_told.taken.cend());
    QStringList mark;
    for (const VideoItem &video : all) {
        if (there.contains(video.path) && !taken.contains(video.path) && !video.watched) {
            mark.append(video.id);
            watched.insert(video.path);
        }
    }

    // What was marked here: sent once. Of what is no longer watched, nothing is taken back.
    QList<WatchedVideo> news;
    const QSet<QString> sent(m_told.sent.cbegin(), m_told.sent.cend());
    for (const VideoItem &video : all) {
        if (video.watched && !sent.contains(video.path) && !there.contains(video.path) && video.name.kind != VideoName::Kind::Other)
            news.append({.path = video.path, .series = {}, .season = 0, .number = 0, .finished = false});
    }
    m_tracker.send(news, m_first ? std::nullopt : std::optional(QDateTime::currentDateTimeUtc()));
    m_first = false;

    const WatchLinkState now{.videos = sorted(videos), .sent = sorted(watched), .taken = sorted(there & videos), .known = true};
    if (now != m_told) {
        m_told = now;
        m_tracker.setState(now);
    }
    if (!mark.isEmpty())
        m_videos.setAllWatched(mark);
}

} // namespace tempest
