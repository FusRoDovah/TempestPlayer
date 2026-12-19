#include "SpotifyEngine.h"

#include "SpotifyApi.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QUrlQuery>

#include <chrono>

using namespace std::chrono_literals;

namespace tempest {
namespace {

constexpr qint64 kSettleMs = 4'000;   // Spotify may still report the old song.
constexpr qint64 kNearEndMs = 3'000;

} // namespace

SpotifyEngine::SpotifyEngine(SpotifyApi &api, QObject *parent) : IPlaybackEngine(parent), m_api(api)
{
    m_poll.setInterval(1s);
    connect(&m_poll, &QTimer::timeout, this, &SpotifyEngine::poll);
    m_tick.setInterval(250ms);
    connect(&m_tick, &QTimer::timeout, this, [this] { setPosition(positionMs()); });
    m_volumeLater.setSingleShot(true);
    m_volumeLater.setInterval(300ms);
    connect(&m_volumeLater, &QTimer::timeout, this, [this] {
        command("PUT", QStringLiteral("me/player/volume?volume_percent=%1").arg(qRound(m_volume * 100)));
    });
}

qint64 SpotifyEngine::positionMs() const
{
    if (m_state != PlaybackState::Playing || !m_sinceReport.isValid())
        return m_reportedMs;
    return std::min(m_reportedMs + m_sinceReport.elapsed(), m_durationMs > 0 ? m_durationMs : m_reportedMs + m_sinceReport.elapsed());
}

void SpotifyEngine::load(const QUrl &source, const LoadOptions &options)
{
    const int id = ++m_loadId;
    m_engaged = false;
    m_sinceFinish.invalidate();
    m_uri = source.toString();
    m_reportedMs = 0;
    m_sinceReport.invalidate();
    setPosition(0);
    setDuration(-1);
    setState(PlaybackState::Loading);
    if (!m_deviceId.isEmpty())
        return start(m_deviceId, options.startMs);
    m_api.get(QStringLiteral("me/player/devices"), [this, id, startMs = options.startMs](const SpotifyApi::Answer &answer) {
        if (id != m_loadId)
            return;
        if (!answer.ok())
            return fail(PlaybackErrorKind::Network, tr("Spotify cannot be reached."));
        const QJsonArray devices = answer.json.object().value(u"devices").toArray();
        QString chosen;
        for (const QJsonValue &value : devices) {
            const QJsonObject device = value.toObject();
            if (device.value(u"is_restricted").toBool())
                continue;
            if (device.value(u"is_active").toBool())
                chosen = device.value(u"id").toString();
            else if (chosen.isEmpty() && device.value(u"type").toString() == u"Computer")
                chosen = device.value(u"id").toString();
        }
        if (chosen.isEmpty() && !devices.isEmpty())
            chosen = devices.first().toObject().value(u"id").toString();
        if (chosen.isEmpty())
            return fail(PlaybackErrorKind::NotFound, tr("No Spotify app is open. Start Spotify on this computer or another device."));
        start(chosen, startMs);
    });
}

void SpotifyEngine::start(const QString &deviceId, qint64 startMs)
{
    const int id = m_loadId;
    m_playingDevice = deviceId;
    const QJsonObject body{{QStringLiteral("uris"), QJsonArray{m_uri}},
                           {QStringLiteral("position_ms"), std::max<qint64>(0, startMs)}};
    m_api.send("PUT", QStringLiteral("me/player/play?device_id=%1").arg(deviceId), QJsonDocument(body),
               [this, id, startMs](const SpotifyApi::Answer &answer) {
        if (id != m_loadId)
            return;
        if (answer.reason == u"PREMIUM_REQUIRED")
            return fail(PlaybackErrorKind::AccessDenied, tr("Playing from TempestPlayer needs Spotify Premium."));
        if (answer.status == 404)
            return fail(PlaybackErrorKind::NotFound, tr("This Spotify device is no longer available."));
        if (!answer.ok())
            return fail(PlaybackErrorKind::Network, tr("Spotify refused to play this song."));
        m_engaged = true;
        m_sinceLoad.start();
        m_reportedMs = startMs;
        m_sinceReport.start();
        setState(PlaybackState::Playing);
        m_tick.start();
        m_poll.start();
        poll();
    });
}

void SpotifyEngine::poll()
{
    const int id = m_loadId;
    m_api.get(QStringLiteral("me/player"), [this, id](const SpotifyApi::Answer &answer) {
        if (id != m_loadId || !m_engaged)
            return;
        if (answer.status == 204) // Nothing plays anywhere.
            return follow({});
        if (answer.ok())
            follow(answer.json.object());
    });
}

void SpotifyEngine::follow(const QJsonObject &player)
{
    const QJsonObject item = player.value(u"item").toObject();
    const bool settling = m_sinceLoad.elapsed() < kSettleMs;
    const bool same = item.value(u"uri").toString() == m_uri;
    if (!same) {
        if (settling)
            return;
        // Our song ended, and Spotify went on by itself or stopped. Or the
        // user chose something else in the Spotify app.
        const bool ended = m_durationMs > 0 && positionMs() >= m_durationMs - kNearEndMs;
        m_engaged = false;
        m_poll.stop();
        m_tick.stop();
        setState(PlaybackState::Stopped);
        if (ended) {
            m_sinceFinish.start();
            emit finished();
        }
        return;
    }
    if (const qint64 duration = item.value(u"duration_ms").toInteger(-1); duration > 0)
        setDuration(duration);
    const bool playing = player.value(u"is_playing").toBool();
    const qint64 progress = player.value(u"progress_ms").toInteger();
    // A song that played to its end stays loaded, paused at the start.
    if (!playing && !settling && progress == 0 && m_durationMs > 0 && positionMs() >= m_durationMs - kNearEndMs) {
        m_engaged = false;
        m_poll.stop();
        m_tick.stop();
        setState(PlaybackState::Stopped);
        m_sinceFinish.start();
        emit finished();
        return;
    }
    m_reportedMs = progress;
    m_sinceReport.start();
    if (const QJsonValue volume = player.value(u"device").toObject().value(u"volume_percent"); volume.isDouble())
        m_volume = volume.toDouble() / 100;
    setState(playing ? PlaybackState::Playing : PlaybackState::Paused);
    setPosition(positionMs());
    m_poll.setInterval(playing ? 1s : 5s);
}

void SpotifyEngine::play()
{
    if (!m_engaged)
        return;
    command("PUT", QStringLiteral("me/player/play"));
    m_reportedMs = positionMs();
    m_sinceReport.start();
    setState(PlaybackState::Playing);
}

void SpotifyEngine::pause()
{
    if (!m_engaged)
        return;
    command("PUT", QStringLiteral("me/player/pause"));
    m_reportedMs = positionMs();
    setState(PlaybackState::Paused);
}

void SpotifyEngine::stop()
{
    ++m_loadId;
    // At the end of the queue, Spotify's autoplay is stopped too.
    const bool justFinished = m_sinceFinish.isValid() && m_sinceFinish.elapsed() < 5'000;
    if ((m_engaged && m_state == PlaybackState::Playing) || justFinished)
        command("PUT", QStringLiteral("me/player/pause"));
    m_sinceFinish.invalidate();
    m_engaged = false;
    m_poll.stop();
    m_tick.stop();
    m_reportedMs = 0;
    setPosition(0);
    setDuration(-1);
    setState(PlaybackState::Stopped);
}

void SpotifyEngine::seek(qint64 positionMs)
{
    if (!m_engaged)
        return;
    positionMs = std::clamp<qint64>(positionMs, 0, m_durationMs > 0 ? m_durationMs : positionMs);
    command("PUT", QStringLiteral("me/player/seek?position_ms=%1").arg(positionMs));
    m_reportedMs = positionMs;
    m_sinceReport.start();
    m_sinceLoad.start(); // Spotify needs a moment to report the new position.
    setPosition(positionMs);
}

void SpotifyEngine::setVolume(double volume)
{
    m_volume = std::clamp(volume, 0.0, 1.0);
    if (m_engaged)
        m_volumeLater.start(); // A dragged slider sends one request, not dozens.
}

void SpotifyEngine::command(const QByteArray &verb, const QString &path, const QJsonDocument &body)
{
    QString target = path;
    if (!m_playingDevice.isEmpty())
        target += (path.contains(u'?') ? u'&' : u'?') + QStringLiteral("device_id=") + m_playingDevice;
    m_api.send(verb, target, body);
}

void SpotifyEngine::fail(PlaybackErrorKind kind, const QString &message)
{
    m_engaged = false;
    m_poll.stop();
    m_tick.stop();
    setState(PlaybackState::Failed);
    emit errorOccurred({kind, message});
}

void SpotifyEngine::setState(PlaybackState state)
{
    if (state == m_state)
        return;
    m_state = state;
    emit stateChanged(state);
}

void SpotifyEngine::setPosition(qint64 positionMs)
{
    if (positionMs == m_positionMs)
        return;
    m_positionMs = positionMs;
    emit positionChanged(positionMs);
}

void SpotifyEngine::setDuration(qint64 durationMs)
{
    if (durationMs == m_durationMs)
        return;
    m_durationMs = durationMs;
    emit durationChanged(durationMs);
}

} // namespace tempest
