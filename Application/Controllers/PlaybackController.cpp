#include "Controllers/PlaybackController.h"

#include <QFileInfo>

#include <algorithm>

namespace tempest {
namespace {

const QString kVolumeKey = QStringLiteral("playback.volume");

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
        if (hasNext())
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
    applyVolume();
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
    m_list.clear();
    m_index = -1;
    load(source, titleFor(source), {});
}

void PlaybackController::playTracks(const QList<TrackItem> &tracks, qsizetype index)
{
    if (index < 0 || index >= tracks.size())
        return;
    m_list = tracks;
    playAt(index);
}

void PlaybackController::next()
{
    if (hasNext())
        playAt(m_index + 1);
}

void PlaybackController::previous()
{
    constexpr qint64 justBeganMs = 3000;
    if (m_index > 0 && m_engine.positionMs() <= justBeganMs)
        playAt(m_index - 1);
    else
        seek(0);
}

void PlaybackController::playAt(qsizetype index)
{
    m_index = index;
    const TrackItem &track = m_list.at(index);
    load(QUrl::fromLocalFile(track.path), track.title, track);
}

void PlaybackController::load(const QUrl &source, const QString &title, const TrackItem &track)
{
    m_source = source;
    m_title = title;
    m_current = track;
    setErrorText({});
    emit mediaChanged();
    m_engine.load(source);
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
            load(QUrl(m_source), QString(m_title), TrackItem(m_current));
    }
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
