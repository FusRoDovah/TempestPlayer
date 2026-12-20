#include "Controllers/PlaybackController.h"

#include "Playback/YouTubeLink.h"

#include <QFileInfo>
#include <QHash>
#include <QRandomGenerator>

#include <algorithm>

namespace tempest {
namespace {

// Spotify's tracks are addresses like "spotify:track:ID"; the rest are files.
QUrl sourceOf(const TrackItem &track)
{
    return track.path.startsWith(u"spotify:") ? QUrl(track.path) : QUrl::fromLocalFile(track.path);
}

const QString kVolumeKey = QStringLiteral("playback.volume");
const QString kShuffleKey = QStringLiteral("playback.shuffle");
const QString kRepeatKey = QStringLiteral("playback.repeat");
const QString kLoudnessKey = QStringLiteral("playback.loudness");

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
        if (const int row = rowAfterEnd(); row >= 0)
            playQueueRow(row);
        else
            emit finished();
    });
    connect(&engine, &IPlaybackEngine::advanced, this, [this] {
        const int row = rowAfterEnd();
        if (row < 0)
            return;
        setMediaFromQueue(row);
        m_next.reset(); // The engine has used it up.
        m_queue.setCurrentIndex(row);
        prepareNext();
    });
    connect(&engine, &IPlaybackEngine::titleChanged, this, [this](const QString &title) {
        if (title.isEmpty() || title == m_title)
            return;
        m_title = title;
        emit titleChanged();
    });
    connect(&engine, &IPlaybackEngine::errorOccurred, this,
            [this](const PlaybackError &error) { setErrorText(describe(error)); });
    connect(&m_queue, &PlayQueue::currentIndexChanged, this, &PlaybackController::hasNextChanged);
    connect(&m_queue, &PlayQueue::contentChanged, this, &PlaybackController::hasNextChanged);
    connect(this, &PlaybackController::repeatChanged, this, &PlaybackController::hasNextChanged);
    connect(this, &PlaybackController::hasNextChanged, this, &PlaybackController::prepareNext);
    connect(this, &PlaybackController::mediaChanged, this, &PlaybackController::gainChanged);
    connect(this, &PlaybackController::mediaChanged, this, &PlaybackController::detailsChanged);
    connect(this, &PlaybackController::loudnessChanged, this, &PlaybackController::gainChanged);
    m_queue.setShuffled(settings.value(kShuffleKey, false).toBool());
    m_repeat = static_cast<Repeat>(std::clamp(settings.value(kRepeatKey, RepeatOff).toInt(), 0, int(RepeatOne)));
    m_loudness = static_cast<Loudness>(
        std::clamp(settings.value(kLoudnessKey, LoudnessOff).toInt(), 0, int(LoudnessAlbum)));
    applyVolume();
    applyLoudness();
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

void PlaybackController::setLoudness(Loudness loudness)
{
    if (loudness == m_loudness)
        return;
    m_loudness = loudness;
    m_settings.setValue(kLoudnessKey, int(loudness));
    applyLoudness();
    emit loudnessChanged();
}

QVariant PlaybackController::gain() const
{
    if (m_loudness == LoudnessOff)
        return {};
    // Like the engine: without an album value the track's own is used.
    const auto gain = m_loudness == LoudnessAlbum && m_current.albumGain ? m_current.albumGain : m_current.trackGain;
    return gain ? QVariant(*gain) : QVariant();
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

void PlaybackController::open(const QUrl &source, qint64 startMs, const QString &title)
{
    m_queue.clear();
    setMedia(source, title.isEmpty() ? titleFor(source) : title, {});
    load(startMs);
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

void PlaybackController::updateDetails(const QList<TrackItem> &tracks)
{
    QHash<QString, TrackItem> byId;
    for (const TrackItem &track : tracks)
        byId.insert(track.id, track);
    byId.remove(QString());
    QList<TrackItem> items = m_queue.items();
    for (TrackItem &item : items) {
        if (const auto found = byId.constFind(item.id); found != byId.cend())
            item = *found;
    }
    m_queue.setItems(items);

    const auto current = byId.constFind(m_current.id);
    // A file that moved plays on; its new place counts the next time.
    if (current == byId.cend())
        return;
    const bool changed = current->title != m_title || current->artists != m_current.artists
        || current->artist != m_current.artist || current->album != m_current.album
        || current->artworkKey != m_current.artworkKey;
    m_current = *current;
    if (!changed)
        return;
    m_title = m_current.title;
    emit detailsChanged();
    emit gainChanged();
    emit titleChanged();
}

void PlaybackController::playQueueRow(int row)
{
    if (row < 0 || row >= m_queue.count())
        return;
    m_queue.setCurrentIndex(row);
    setMediaFromQueue(row);
    load();
}

void PlaybackController::load(qint64 startMs)
{
    m_engine.load(m_source, {.startMs = startMs});
    m_next.reset(); // Loading makes the engine forget it.
    prepareNext();
}

int PlaybackController::rowAfterEnd() const
{
    if (m_repeat == RepeatOne && m_queue.currentIndex() >= 0)
        return m_queue.currentIndex();
    return hasNext() ? (m_queue.currentIndex() + 1) % m_queue.count() : -1;
}

void PlaybackController::prepareNext()
{
    std::optional<QUrl> next;
    if (const int row = rowAfterEnd(); row >= 0)
        next = sourceOf(m_queue.items().at(row));
    if (next == m_next)
        return;
    m_next = next;
    m_engine.setNext(next);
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
    setMedia(sourceOf(track), track.title, track);
}

void PlaybackController::setMedia(const QUrl &source, const QString &title, const TrackItem &track)
{
    m_source = source;
    m_title = title;
    m_current = track;
    setErrorText({});
    emit mediaChanged();
    emit titleChanged();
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
    load();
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

void PlaybackController::applyLoudness()
{
    m_engine.setLoudnessMode(m_loudness == LoudnessTrack   ? LoudnessMode::Track
                             : m_loudness == LoudnessAlbum ? LoudnessMode::Album
                                                           : LoudnessMode::Off);
}

QString PlaybackController::describe(const PlaybackError &error) const
{
    const bool isFile = m_source.isLocalFile();
    const bool isYouTube = YouTubeLink::parse(m_source).has_value();
    // Spotify's engine writes its own messages.
    if (m_source.scheme() == u"spotify" && !error.message.isEmpty())
        return error.message;
    switch (error.kind) {
    case PlaybackErrorKind::NotFound:
        return isFile ? tr("This file no longer exists.") : tr("There is nothing at this address.");
    case PlaybackErrorKind::AccessDenied:
        return isFile      ? tr("TempestPlayer is not allowed to open this file.")
               : isYouTube ? tr("The owner allows this video only on YouTube itself.")
                           : tr("The server refuses access to this address.");
    case PlaybackErrorKind::UnsupportedFormat:
        return isFile ? tr("This file is damaged or not a supported format.")
                      : tr("This address leads to a web page or to an unsupported format.");
    case PlaybackErrorKind::Network:
        return error.message.startsWith(u"HTTP") ? tr("The server answered with an error: %1").arg(error.message)
                                                 : tr("The address could not be reached.");
    case PlaybackErrorKind::Internal:
        break;
    }
    return tr("Playback failed: %1").arg(error.message);
}

void PlaybackController::setErrorText(const QString &text)
{
    if (text == m_errorText)
        return;
    m_errorText = text;
    emit errorTextChanged();
}

} // namespace tempest
