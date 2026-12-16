#include "Controllers/PlaybackController.h"

#include <QFileInfo>
#include <QRandomGenerator>

#include <algorithm>

namespace tempest {
namespace {

const QString kVolumeKey = QStringLiteral("playback.volume");
const QString kShuffleKey = QStringLiteral("playback.shuffle");
const QString kRepeatKey = QStringLiteral("playback.repeat");

QString titleFor(const QUrl &source)
{
    if (source.isLocalFile())
        return QFileInfo(source.toLocalFile()).completeBaseName();
    // Leave out the query: it can contain access tokens.
    return source.fileName().isEmpty() ? source.host() : source.fileName();
}

} // namespace

PlaybackController::PlaybackController(IPlaybackEngine &engine, ISettingsStore &settings, QObject *parent)
    : QObject(parent), m_engine(engine), m_settings(settings),
      m_volume(std::clamp(settings.value(kVolumeKey, 1.0).toDouble(1.0), 0.0, 1.0))
{
    connect(&engine, &IPlaybackEngine::stateChanged, this, &PlaybackController::stateChanged);
    connect(&engine, &IPlaybackEngine::positionChanged, this, &PlaybackController::positionChanged);
    connect(&engine, &IPlaybackEngine::durationChanged, this, &PlaybackController::durationChanged);
    connect(&engine, &IPlaybackEngine::hasVideoChanged, this, &PlaybackController::hasVideoChanged);
    connect(&engine, &IPlaybackEngine::finished, this, [this] {
        if (m_repeat == RepeatOne && m_queue.currentIndex() >= 0)
            playQueueRow(m_queue.currentIndex());
        else if (hasNext())
            next();
        else
            emit finished();
    });
    connect(&engine, &IPlaybackEngine::errorOccurred, this, [this](const PlaybackError &error) {
        switch (error.kind) {
        case PlaybackErrorKind::NotFound:
            return setErrorText(tr("This file no longer exists."));
        case PlaybackErrorKind::AccessDenied:
            return setErrorText(tr("TempestPlayer is not allowed to open this file."));
        case PlaybackErrorKind::UnsupportedFormat:
            return setErrorText(tr("This file is damaged or not a supported format."));
        case PlaybackErrorKind::Network:
            return setErrorText(tr("The address could not be reached."));
        case PlaybackErrorKind::Internal:
            return setErrorText(tr("Playback failed: %1").arg(error.message));
        }
    });
    connect(&m_queue, &PlayQueue::currentIndexChanged, this, &PlaybackController::hasNextChanged);
    connect(&m_queue, &PlayQueue::contentChanged, this, &PlaybackController::hasNextChanged);
    connect(this, &PlaybackController::repeatChanged, this, &PlaybackController::hasNextChanged);
    m_queue.setShuffled(settings.value(kShuffleKey, false).toBool());
    m_repeat = static_cast<Repeat>(std::clamp(settings.value(kRepeatKey, RepeatOff).toInt(), 0, int(RepeatOne)));
    applyVolume();
}

bool PlaybackController::hasNext() const
{
    return m_queue.currentIndex() + 1 < m_queue.count() || (m_repeat == RepeatAll && m_queue.count() > 0);
}

void PlaybackController::setShuffle(bool shuffle)
{
    if (shuffle == m_queue.isShuffled())
        return;
    m_queue.setShuffled(shuffle);
    m_settings.setValue(kShuffleKey, shuffle);
    emit shuffleChanged();
}

void PlaybackController::setRepeat(Repeat repeat)
{
    if (repeat == m_repeat)
        return;
    m_repeat = repeat;
    m_settings.setValue(kRepeatKey, int(repeat));
    emit repeatChanged();
}

bool PlaybackController::isBusy() const
{
    return m_engine.state() == PlaybackState::Loading || m_engine.state() == PlaybackState::Buffering;
}

void PlaybackController::setVolume(double volume)
{
    volume = std::clamp(volume, 0.0, 1.0);
    if (volume == m_volume && !m_muted)
        return;
    m_volume = volume;
    m_muted = false;
    m_settings.setValue(kVolumeKey, m_volume);
    applyVolume();
    emit volumeChanged();
}

void PlaybackController::setMuted(bool muted)
{
    if (muted == m_muted)
        return;
    m_muted = muted;
    applyVolume();
    emit volumeChanged();
}

void PlaybackController::setSpeed(double speed)
{
    m_engine.setSpeed(speed);
    emit speedChanged();
}

void PlaybackController::open(const QUrl &source)
{
    m_queue.clear();
    setMedia(source, titleFor(source), {});
    m_engine.load(source);
}

void PlaybackController::playTracks(const QList<TrackItem> &tracks, int index)
{
    if (tracks.isEmpty() || index >= tracks.size())
        return;
    if (index < 0)
        index = shuffle() ? QRandomGenerator::global()->bounded(static_cast<int>(tracks.size())) : 0;
    m_queue.replace(tracks, index);
    playQueueRow(m_queue.currentIndex());
}

void PlaybackController::enqueue(const QList<TrackItem> &tracks, bool next)
{
    if (!hasMedia())
        return playTracks(tracks, -1);
    if (next)
        m_queue.insertNext(tracks);
    else
        m_queue.append(tracks);
}

void PlaybackController::restoreQueue(const QList<TrackItem> &tracks, int index)
{
    if (hasMedia() || tracks.isEmpty())
        return;
    // The saved order already is the shuffled one.
    const bool shuffled = m_queue.isShuffled();
    m_queue.setShuffled(false);
    m_queue.replace(tracks, std::max(index, 0));
    m_queue.markShuffled(shuffled);
    setMediaFromQueue(m_queue.currentIndex());
}

void PlaybackController::playQueueRow(int row)
{
    if (row < 0 || row >= m_queue.count())
        return;
    m_queue.setCurrentIndex(row);
    setMediaFromQueue(row);
    m_engine.load(m_source);
}

void PlaybackController::moveInQueue(int from, int to)
{
    m_queue.move(from, to);
}

void PlaybackController::removeFromQueue(int row)
{
    const bool wasCurrent = row >= 0 && row == m_queue.currentIndex();
    const bool wasPlaying = isPlaying();
    m_queue.remove(row);
    if (!wasCurrent)
        return;
    if (row < m_queue.count() && wasPlaying)
        return playQueueRow(row);
    m_engine.stop();
    if (row < m_queue.count()) {
        m_queue.setCurrentIndex(row);
        setMediaFromQueue(row);
    } else {
        setMedia({}, {}, {});
    }
}

void PlaybackController::clearQueue()
{
    m_queue.clear();
}

void PlaybackController::next()
{
    if (hasNext())
        playQueueRow((m_queue.currentIndex() + 1) % m_queue.count());
}

void PlaybackController::previous()
{
    constexpr qint64 justBeganMs = 3000;
    if (m_queue.currentIndex() > 0 && m_engine.positionMs() <= justBeganMs)
        playQueueRow(m_queue.currentIndex() - 1);
    else
        seek(0);
}

void PlaybackController::setMediaFromQueue(int row)
{
    const TrackItem track = m_queue.items().at(row);
    setMedia(QUrl::fromLocalFile(track.path), track.title, track);
}

void PlaybackController::setMedia(const QUrl &source, const QString &title, const TrackItem &track)
{
    m_source = source;
    m_title = title;
    m_current = track;
    setErrorText({});
    emit mediaChanged();
}

void PlaybackController::togglePlay()
{
    switch (m_engine.state()) {
    case PlaybackState::Playing:
    case PlaybackState::Buffering:
        return m_engine.pause();
    case PlaybackState::Paused:
        return m_engine.play();
    case PlaybackState::Loading:
        return;
    case PlaybackState::Stopped:
    case PlaybackState::Failed:
        if (hasMedia())
            restart();
    }
}

void PlaybackController::restart()
{
    setErrorText({});
    emit mediaChanged(); // Counts as playing it again.
    m_engine.load(m_source);
}

void PlaybackController::stop()
{
    m_engine.stop();
}

void PlaybackController::seek(qint64 positionMs)
{
    m_engine.seek(positionMs);
}

void PlaybackController::seekBy(qint64 offsetMs)
{
    m_engine.seek(m_engine.positionMs() + offsetMs);
}

void PlaybackController::applyVolume()
{
    m_engine.setVolume(m_muted ? 0.0 : m_volume);
}

void PlaybackController::setErrorText(const QString &text)
{
    if (text == m_errorText)
        return;
    m_errorText = text;
    emit errorTextChanged();
}

} // namespace tempest
