#include "Controllers/StreamController.h"

#include "Controllers/PlaybackController.h"
#include "Models/LibraryModels.h"
#include "Playback/YouTubeLink.h"

#include <QRegularExpression>

#include <chrono>

using namespace std::chrono_literals;

namespace tempest {
namespace {

QString bitRateText(double bitsPerSecond)
{
    if (bitsPerSecond <= 0)
        return {};
    return bitsPerSecond >= 1e6 ? StreamController::tr("%1 Mbit/s").arg(bitsPerSecond / 1e6, 0, 'f', 1)
                                : StreamController::tr("%1 kbit/s").arg(qRound(bitsPerSecond / 1e3));
}

} // namespace

StreamController::StreamController(IPlaybackEngine &engine, PlaybackController &player, QObject *parent)
    : QObject(parent), m_engine(engine), m_player(player)
{
    m_timer.setInterval(1s);
    connect(&m_timer, &QTimer::timeout, this, &StreamController::update);
    connect(&player, &PlaybackController::stateChanged, this, &StreamController::update);
    connect(&player, &PlaybackController::mediaChanged, this, &StreamController::update);
    connect(&player, &PlaybackController::errorTextChanged, this, [this] {
        if (!m_player.errorText().isEmpty() && !m_player.source().isLocalFile())
            setFailed(m_player.source(), m_player.errorText());
    });
    connect(&player, &PlaybackController::stateChanged, this, [this] {
        if (m_player.state() == PlaybackState::Playing && m_player.source() == m_failed)
            setFailed({}, {});
    });
}

bool StreamController::isActive() const
{
    const PlaybackState state = m_player.state();
    return m_player.hasMedia() && !m_player.source().isLocalFile() && !isYouTube(m_player.source())
        && m_player.source().scheme() != u"spotify"
        && state != PlaybackState::Stopped && state != PlaybackState::Failed;
}

bool StreamController::isBuffering() const
{
    return isActive() && m_player.isBusy();
}

QString StreamController::downloadSpeed() const
{
    return bitRateText(double(m_stats.downloadBytesPerSecond) * 8);
}

QVariantList StreamController::details() const
{
    QString video = videoQualityText(m_stats.width, m_stats.height, m_stats.videoCodec);
    if (m_stats.height > 0 && m_stats.framesPerSecond > 0)
        video += tr(", %1 fps").arg(qRound(m_stats.framesPerSecond));
    QString audio = m_stats.audioCodec.toUpper();
    if (m_stats.audioBitsPerSecond > 0)
        audio += u' ' + bitRateText(m_stats.audioBitsPerSecond);
    const auto row = [](const QString &label, const QString &value) {
        return QVariantMap{{QStringLiteral("label"), label}, {QStringLiteral("value"), value.isEmpty() ? tr("None") : value}};
    };
    const double total = m_stats.videoBitsPerSecond + m_stats.audioBitsPerSecond;
    return {
        row(tr("Video"), video),
        row(tr("Audio"), audio),
        row(tr("Bit rate"), total > 0 ? bitRateText(total) : tr("Unknown")),
        row(tr("Loaded ahead"), tr("%1 s").arg(m_stats.bufferedMs / 1000)),
    };
}

QString StreamController::failedAddress() const
{
    return m_failed.toDisplayString(QUrl::RemoveUserInfo | QUrl::RemoveQuery | QUrl::RemoveFragment);
}

void StreamController::setWatching(bool watching)
{
    if (watching == isWatching())
        return;
    watching ? m_timer.start() : m_timer.stop();
    emit watchingChanged();
    update();
}

std::optional<QUrl> StreamController::addressFrom(const QString &text)
{
    const QString trimmed = text.trimmed();
    static const QRegularExpression scheme(QStringLiteral("^[A-Za-z][A-Za-z0-9+.-]*://"));
    const QUrl url(scheme.match(trimmed).hasMatch() ? trimmed : u"https://" + trimmed, QUrl::StrictMode);
    static const QStringList schemes{QStringLiteral("http"), QStringLiteral("https"), QStringLiteral("rtsp"),
                                     QStringLiteral("rtsps")};
    const QString host = url.host();
    const bool isHost = host.contains(u'.') || host.contains(u':') || host == u"localhost";
    if (!url.isValid() || !schemes.contains(url.scheme()) || !isHost)
        return std::nullopt;
    return url;
}

bool StreamController::isYouTube(const QUrl &address)
{
    return YouTubeLink::parse(address).has_value();
}

bool StreamController::open(const QString &text)
{
    const std::optional<QUrl> address = addressFrom(text);
    if (address)
        emit openRequested(*address);
    return address.has_value();
}

void StreamController::retry()
{
    if (m_failed.isValid())
        emit openRequested(m_failed);
}

void StreamController::update()
{
    m_stats = isWatching() && isActive() ? m_engine.streamStats() : StreamStats{};
    emit statsChanged();
}

void StreamController::setFailed(const QUrl &address, const QString &reason)
{
    m_failed = address;
    m_failedReason = reason;
    emit failedChanged();
}

} // namespace tempest
