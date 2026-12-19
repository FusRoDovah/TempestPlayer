#include "YouTubeEngine.h"

#include "YouTubePage.h"

#include <QJsonDocument>
#include <QRandomGenerator>
#include <QTcpServer>
#include <QTcpSocket>

#include <algorithm>
#include <array>
#include <chrono>

using namespace std::chrono_literals;

namespace tempest {
namespace {

constexpr qsizetype kLongestRequest = 64 * 1024;
constexpr auto kPatience = 25s;

QByteArray createSecret()
{
    std::array<quint32, 4> random{};
    QRandomGenerator::system()->fillRange(random.data(), random.size());
    return QByteArray(reinterpret_cast<const char *>(random.data()), sizeof(random)).toHex();
}

qint64 milliseconds(const QJsonValue &seconds)
{
    return qRound64(seconds.toDouble() * 1000);
}

} // namespace

YouTubeEngine::YouTubeEngine(QObject *parent)
    : IPlaybackEngine(parent), m_server(new QTcpServer(this)), m_secret(createSecret())
{
    connect(m_server, &QTcpServer::newConnection, this, &YouTubeEngine::accept);
    m_patience.setSingleShot(true);
    m_patience.setInterval(kPatience);
    connect(&m_patience, &QTimer::timeout, this,
            [this] { fail(PlaybackErrorKind::Network, QStringLiteral("YouTube did not answer")); });
}

YouTubeEngine::~YouTubeEngine() = default;

void YouTubeEngine::load(const QUrl &source, const LoadOptions &options)
{
    reset(PlaybackState::Loading);
    const std::optional<YouTubeLink> link = YouTubeLink::parse(source);
    if (!link || (!m_server->isListening() && !m_server->listen(QHostAddress::LocalHost))) {
        QMetaObject::invokeMethod(this, [this, id = m_loadId] {
            if (id == m_loadId)
                fail(PlaybackErrorKind::Internal, QStringLiteral("Not a YouTube video"));
        }, Qt::QueuedConnection);
        return;
    }
    m_link = *link;
    if (options.startMs > 0)
        m_link.startMs = options.startMs;
    m_startPaused = options.startPaused;
    // Browsers always find names like this on the computer itself.
    m_page = QUrl(QStringLiteral("http://tempestplayer.localhost:%1/%2/%3")
                      .arg(m_server->serverPort()).arg(QLatin1StringView(m_secret)).arg(m_loadId));
    m_patience.start();
    emit pageChanged();
    setHasVideo(true);
}

void YouTubeEngine::setShown(bool shown)
{
    if (shown == m_shown)
        return;
    m_shown = shown;
    emit shownChanged();
    if (!shown)
        pause();
    else if (std::exchange(m_playWhenShown, false))
        play();
}

void YouTubeEngine::play()
{
    if (!m_ready)
        return;
    if (m_shown)
        return script(QStringLiteral("tp.play()"));
    m_playWhenShown = true;
    emit showRequested();
}

void YouTubeEngine::pause()
{
    m_playWhenShown = false;
    script(QStringLiteral("tp.pause()"));
}

void YouTubeEngine::stop()
{
    reset(PlaybackState::Stopped);
}

void YouTubeEngine::seek(qint64 positionMs)
{
    if (!m_ready)
        return;
    positionMs = std::max<qint64>(0, positionMs);
    if (m_durationMs >= 0)
        positionMs = std::min(positionMs, m_durationMs);
    script(QStringLiteral("tp.seek(%1, %2)").arg(++m_seeks).arg(double(positionMs) / 1000, 0, 'f', 3));
    setPosition(positionMs);
}

void YouTubeEngine::setVolume(double volume)
{
    m_volume = std::clamp(volume, 0.0, 1.0);
    script(QStringLiteral("tp.volume(%1)").arg(qRound(m_volume * 100)));
}

void YouTubeEngine::setSpeed(double speed)
{
    m_speed = std::clamp(speed, 0.25, 4.0);
    script(QStringLiteral("tp.speed(%1)").arg(m_speed));
}

void YouTubeEngine::script(const QString &call)
{
    if (m_ready)
        emit scriptRequested(call);
}

void YouTubeEngine::accept()
{
    while (QTcpSocket *socket = m_server->nextPendingConnection()) {
        connect(socket, &QTcpSocket::readyRead, this, [this, socket] { read(*socket); });
        connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
    }
}

void YouTubeEngine::read(QTcpSocket &socket)
{
    // One connection can carry many requests.
    while (socket.bytesAvailable() > 0) {
        const QByteArray data = socket.peek(kLongestRequest);
        const qsizetype headerEnd = data.indexOf("\r\n\r\n");
        qsizetype bodySize = 0;
        if (headerEnd >= 0) {
            const QByteArray headers = data.first(headerEnd).toLower() + "\r\n";
            if (const qsizetype at = headers.indexOf("\r\ncontent-length:"); at >= 0) {
                const qsizetype value = at + qsizetype(sizeof("\r\ncontent-length:")) - 1;
                bodySize = headers.mid(value, headers.indexOf("\r\n", value) - value).trimmed().toInt();
            }
        }
        const qsizetype size = headerEnd + 4 + bodySize;
        if (headerEnd < 0 || bodySize < 0 || size > data.size()) {
            if (data.size() >= kLongestRequest || bodySize < 0 || size > kLongestRequest)
                socket.abort();
            return; // The rest has yet to arrive.
        }
        socket.skip(size);

        const QList<QByteArray> request = data.first(data.indexOf("\r\n")).split(' ');
        const QByteArray expected = '/' + m_secret + '/' + QByteArray::number(m_loadId);
        if (m_page.isEmpty() || request.value(1) != expected) {
            answer(socket, "404 Not Found");
        } else if (request.value(0) == "GET") {
            answer(socket, "200 OK",
                   youTubePage({.link = m_link, .volume = m_volume, .speed = m_speed, .startPaused = m_startPaused}));
        } else {
            answer(socket, "204 No Content");
            follow(QJsonDocument::fromJson(data.mid(headerEnd + 4, bodySize)).object());
        }
    }
}

void YouTubeEngine::answer(QTcpSocket &socket, const QByteArray &status, const QByteArray &body) const
{
    QByteArray head = "HTTP/1.1 " + status + "\r\nCache-Control: no-store\r\n";
    if (!body.isEmpty()) {
        head += "Content-Type: text/html; charset=utf-8\r\n"
                "Content-Security-Policy: default-src 'none'; connect-src 'self'; style-src 'unsafe-inline'; "
                "script-src 'unsafe-inline' https://www.youtube.com; "
                "frame-src https://www.youtube.com https://www.youtube-nocookie.com\r\n"
                // This is how YouTube learns which application it is, as its rules demand.
                "Referrer-Policy: strict-origin-when-cross-origin\r\n";
    }
    if (status != "204 No Content")
        head += "Content-Length: " + QByteArray::number(body.size()) + "\r\n";
    socket.write(head + "\r\n" + body);
}

void YouTubeEngine::follow(const QJsonObject &report)
{
    if (m_state == PlaybackState::Failed || m_state == PlaybackState::Stopped) {
        // Pressing play in YouTube's player after the end is fine, though.
        if (m_state == PlaybackState::Failed || report[u"state"].toInt() != 1)
            return;
    }
    if (const QJsonValue error = report[u"error"]; !error.isUndefined()) {
        qWarning("YouTube refused to play: error %d", error.toInt());
        switch (error.toInt()) {
        case 2:
        case 100:
            return fail(PlaybackErrorKind::NotFound, QStringLiteral("YouTube error %1").arg(error.toInt()));
        case 101:
        case 150:
            return fail(PlaybackErrorKind::AccessDenied, QStringLiteral("YouTube error %1").arg(error.toInt()));
        case 0:
            return fail(PlaybackErrorKind::Network, QStringLiteral("YouTube cannot be reached"));
        default:
            return fail(PlaybackErrorKind::Internal, QStringLiteral("YouTube error %1").arg(error.toInt()));
        }
    }
    if (!report.contains(u"state"))
        return;
    if (!m_ready) {
        m_ready = true;
        m_patience.stop();
        setVolume(m_volume); // Might have changed since the page was made.
        if (!m_shown)
            pause();
    }

    if (const QString title = report[u"title"].toString(); !title.isEmpty() && title != m_title) {
        m_title = title;
        emit titleChanged(title);
    }
    if (const qint64 duration = milliseconds(report[u"duration"]); duration > 0)
        setDuration(duration);
    if (report[u"seeks"].toInt() >= m_seeks)
        setPosition(milliseconds(report[u"position"]));

    switch (report[u"state"].toInt(-1)) {
    case 0:
        if (!report[u"last"].toBool(true))
            break; // YouTube goes on with the playlist.
        setState(PlaybackState::Stopped);
        emit finished();
        break;
    case 1:
        setState(PlaybackState::Playing);
        break;
    case 2:
        setState(PlaybackState::Paused);
        break;
    case 3:
        setState(PlaybackState::Buffering);
        break;
    case 5:
        setState(PlaybackState::Paused);
        break;
    default:
        // Not started. If YouTube wants a click first, play() works as well.
        if (m_startPaused || !m_shown)
            setState(PlaybackState::Paused);
        break;
    }
}

void YouTubeEngine::fail(PlaybackErrorKind kind, const QString &message)
{
    const int id = m_loadId;
    m_patience.stop();
    m_ready = false;
    setState(PlaybackState::Failed);
    if (id == m_loadId)
        emit errorOccurred({kind, message});
}

void YouTubeEngine::reset(PlaybackState state)
{
    ++m_loadId;
    m_patience.stop();
    m_ready = false;
    m_playWhenShown = false;
    m_seeks = 0;
    m_title.clear();
    if (!m_page.isEmpty()) {
        m_page.clear();
        emit pageChanged();
    }
    setHasVideo(false);
    setPosition(0);
    setDuration(-1);
    setState(state);
}

void YouTubeEngine::setState(PlaybackState state)
{
    if (state == m_state)
        return;
    m_state = state;
    emit stateChanged(state);
}

void YouTubeEngine::setPosition(qint64 positionMs)
{
    if (positionMs == m_positionMs)
        return;
    m_positionMs = positionMs;
    emit positionChanged(positionMs);
}

void YouTubeEngine::setDuration(qint64 durationMs)
{
    if (durationMs == m_durationMs)
        return;
    m_durationMs = durationMs;
    emit durationChanged(durationMs);
}

void YouTubeEngine::setHasVideo(bool hasVideo)
{
    if (hasVideo == m_hasVideo)
        return;
    m_hasVideo = hasVideo;
    emit hasVideoChanged(hasVideo);
}

} // namespace tempest
