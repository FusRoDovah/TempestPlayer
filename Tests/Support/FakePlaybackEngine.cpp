#include "FakePlaybackEngine.h"

#include <QFile>

#include <algorithm>

namespace tempest {

void FakePlaybackEngine::load(const QUrl &source, const LoadOptions &options)
{
    const int id = ++m_loadId;
    m_next.reset();
    setPosition(0);
    setDuration(-1);
    setTracks({});
    setState(PlaybackState::Loading);

    // Finish later, as a real engine would.
    QMetaObject::invokeMethod(this, [this, id, source, options] {
        if (id != m_loadId)
            return; // Replaced or stopped in the meantime.
        if (!source.isLocalFile() || !QFile::exists(source.toLocalFile())) {
            setState(PlaybackState::Failed);
            emit errorOccurred({PlaybackErrorKind::NotFound, QStringLiteral("File not found")});
            return;
        }
        setDuration(m_fileDurationMs);
        setPosition(std::clamp<qint64>(options.startMs, 0, m_fileDurationMs));
        setState(options.startPaused ? PlaybackState::Paused : PlaybackState::Playing);
    }, Qt::QueuedConnection);
}

void FakePlaybackEngine::play()
{
    if (m_state == PlaybackState::Paused)
        setState(PlaybackState::Playing);
}

void FakePlaybackEngine::pause()
{
    if (m_state == PlaybackState::Playing)
        setState(PlaybackState::Paused);
}

void FakePlaybackEngine::stop()
{
    ++m_loadId;
    m_next.reset();
    setPosition(0);
    setDuration(-1);
    setTracks({});
    setState(PlaybackState::Stopped);
}

void FakePlaybackEngine::seek(qint64 positionMs)
{
    if (isLoaded())
        setPosition(std::clamp<qint64>(positionMs, 0, m_durationMs));
}

void FakePlaybackEngine::selectTrack(TrackKind kind, int id)
{
    QList<MediaTrack> tracks = m_tracks;
    for (MediaTrack &track : tracks) {
        if (track.kind == kind)
            track.selected = track.id == id;
    }
    setTracks(tracks);
}

void FakePlaybackEngine::addSubtitles(const QUrl &file)
{
    if (!QFile::exists(file.toLocalFile())) {
        emit subtitlesRejected();
        return;
    }
    QList<MediaTrack> tracks = m_tracks;
    const auto id = 1 + static_cast<int>(std::ranges::count(tracks, TrackKind::Subtitle, &MediaTrack::kind));
    tracks.append({.kind = TrackKind::Subtitle, .id = id, .title = file.fileName(), .codec = QStringLiteral("subrip")});
    setTracks(tracks);
    selectTrack(TrackKind::Subtitle, id);
}

void FakePlaybackEngine::setTracks(const QList<MediaTrack> &tracks)
{
    if (m_tracks == tracks)
        return;
    m_tracks = tracks;
    emit tracksChanged();
}

void FakePlaybackEngine::setVolume(double volume)
{
    m_volume = std::clamp(volume, 0.0, 1.0);
}

void FakePlaybackEngine::setSpeed(double speed)
{
    m_speed = std::clamp(speed, 0.25, 4.0);
}

void FakePlaybackEngine::advance(qint64 realTimeMs)
{
    if (m_state != PlaybackState::Playing)
        return;
    setPosition(std::min(m_durationMs, m_positionMs + qRound64(double(realTimeMs) * m_speed)));
    if (m_positionMs == m_durationMs) {
        if (m_next && QFile::exists(m_next->toLocalFile())) {
            m_next.reset();
            setPosition(0);
            emit advanced();
            return;
        }
        stop();
        emit finished();
    }
}

void FakePlaybackEngine::setHasVideo(bool hasVideo)
{
    if (m_hasVideo == hasVideo)
        return;
    m_hasVideo = hasVideo;
    emit hasVideoChanged(hasVideo);
}

bool FakePlaybackEngine::isLoaded() const
{
    return m_state == PlaybackState::Playing || m_state == PlaybackState::Paused;
}

void FakePlaybackEngine::setState(PlaybackState state)
{
    if (m_state == state)
        return;
    m_state = state;
    emit stateChanged(state);
}

void FakePlaybackEngine::setPosition(qint64 positionMs)
{
    if (m_positionMs == positionMs)
        return;
    m_positionMs = positionMs;
    emit positionChanged(positionMs);
}

void FakePlaybackEngine::setDuration(qint64 durationMs)
{
    if (m_durationMs == durationMs)
        return;
    m_durationMs = durationMs;
    emit durationChanged(durationMs);
}

} // namespace tempest
