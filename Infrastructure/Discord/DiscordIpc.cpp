#include "DiscordIpc.h"

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>
#include <QLoggingCategory>
#include <QUuid>
#include <QtEndian>

#include <chrono>

using namespace std::chrono_literals;

namespace tempest {
namespace {

Q_LOGGING_CATEGORY(lcDiscord, "tempest.discord")

enum Opcode : quint32 { Handshake = 0, Frame = 1, Close = 2, Ping = 3, Pong = 4 };

constexpr int kPipes = 10;
constexpr qsizetype kLongestFrame = 64 * 1024;

/// Discord wants 2 to 128 characters.
QString fitted(QString text)
{
    text = text.simplified();
    if (text.size() > 128)
        text = text.first(127) + u'…';
    return text.isEmpty() || text.size() >= 2 ? text : text + u' ';
}

QJsonObject toJson(const PresenceActivity &activity)
{
    QJsonObject json{
        // Discord shows "Playing", "Listening to" or "Watching" for these.
        {QStringLiteral("type"), activity.asGame ? 0 : activity.kind == PresenceActivity::Kind::Watching ? 3 : 2},
        // The status in the member list names the item, not the application.
        {QStringLiteral("status_display_type"), 2},
        {QStringLiteral("details"), fitted(activity.details)},
    };
    if (const QString state = fitted(activity.state); !state.isEmpty())
        json.insert(QStringLiteral("state"), state);
    if (activity.startMs > 0) {
        QJsonObject timestamps{{QStringLiteral("start"), activity.startMs}};
        if (activity.endMs > activity.startMs)
            timestamps.insert(QStringLiteral("end"), activity.endMs);
        json.insert(QStringLiteral("timestamps"), timestamps);
    }
    if (!activity.imageUrl.isEmpty())
        json.insert(QStringLiteral("assets"), QJsonObject{{QStringLiteral("large_image"), activity.imageUrl}});
    return json;
}

} // namespace

DiscordIpc::DiscordIpc(QString applicationId, QString pipePrefix, QObject *parent)
    : IPresence(parent), m_applicationId(std::move(applicationId)), m_pipePrefix(std::move(pipePrefix)),
      m_socket(new QLocalSocket(this))
{
    m_retry.setSingleShot(true);
    m_retry.setInterval(15s);
    connect(&m_retry, &QTimer::timeout, this, [this] {
        m_pipe = 0;
        connectNext();
    });
    connect(m_socket, &QLocalSocket::connected, this, [this] {
        m_buffer.clear();
        send(Handshake, QJsonDocument(QJsonObject{{QStringLiteral("v"), 1},
                                                  {QStringLiteral("client_id"), m_applicationId}})
                            .toJson(QJsonDocument::Compact));
    });
    connect(m_socket, &QLocalSocket::readyRead, this, &DiscordIpc::read);
    connect(m_socket, &QLocalSocket::errorOccurred, this, [this] {
        if (!m_ready && m_socket->state() != QLocalSocket::ConnectedState) {
            ++m_pipe; // Perhaps another Discord, such as the test version.
            QMetaObject::invokeMethod(this, &DiscordIpc::connectNext, Qt::QueuedConnection);
        }
    });
    connect(m_socket, &QLocalSocket::disconnected, this, [this] {
        const bool wasReady = std::exchange(m_ready, false);
        if (wasReady) {
            qCInfo(lcDiscord, "Discord closed the connection");
            emit connectedChanged();
        }
        if (m_enabled && !m_retry.isActive())
            m_retry.start();
    });
}

DiscordIpc::~DiscordIpc()
{
    if (m_ready) {
        // Otherwise the activity would stay until Discord notices.
        m_activity.reset();
        sendActivity();
        m_socket->flush();
    }
}

void DiscordIpc::setEnabled(bool enabled)
{
    if (enabled == m_enabled)
        return;
    m_enabled = enabled;
    if (enabled) {
        m_pipe = 0;
        connectNext();
        return;
    }
    m_retry.stop();
    if (m_ready) {
        std::optional<PresenceActivity> kept = m_activity;
        m_activity.reset();
        sendActivity();
        m_activity = kept;
        m_socket->flush();
    }
    m_socket->abort();
}

void DiscordIpc::setActivity(const std::optional<PresenceActivity> &activity)
{
    m_activity = activity;
    if (m_ready)
        sendActivity();
}

void DiscordIpc::connectNext()
{
    if (!m_enabled || m_socket->state() != QLocalSocket::UnconnectedState)
        return;
    if (m_pipe >= kPipes) {
        m_retry.start(); // Discord is not running.
        return;
    }
    m_socket->connectToServer(m_pipePrefix + QString::number(m_pipe));
}

void DiscordIpc::read()
{
    m_buffer += m_socket->readAll();
    while (m_buffer.size() >= 8) {
        const quint32 opcode = qFromLittleEndian<quint32>(m_buffer.constData());
        const quint32 length = qFromLittleEndian<quint32>(m_buffer.constData() + 4);
        if (length > kLongestFrame) {
            qCWarning(lcDiscord, "Unexpected answer from Discord");
            return disconnectLater();
        }
        if (m_buffer.size() < 8 + qsizetype(length))
            return;
        const QByteArray payload = m_buffer.mid(8, length);
        m_buffer.remove(0, 8 + length);

        const QJsonObject message = QJsonDocument::fromJson(payload).object();
        switch (opcode) {
        case Frame:
            if (message.value(u"evt").toString() == u"READY" && !m_ready) {
                m_ready = true;
                qCInfo(lcDiscord, "Connected to Discord");
                emit connectedChanged();
                sendActivity();
            } else if (message.value(u"evt").toString() == u"ERROR") {
                qCWarning(lcDiscord, "Discord refused: %s",
                          qPrintable(message.value(u"data").toObject().value(u"message").toString()));
            }
            break;
        case Ping:
            send(Pong, payload);
            break;
        case Close:
            qCWarning(lcDiscord, "Discord ended the connection: %s", qPrintable(message.value(u"message").toString()));
            disconnectLater();
            return;
        default:
            break;
        }
    }
}

void DiscordIpc::send(quint32 opcode, const QByteArray &json)
{
    QByteArray frame(8, Qt::Uninitialized);
    qToLittleEndian<quint32>(opcode, frame.data());
    qToLittleEndian<quint32>(quint32(json.size()), frame.data() + 4);
    m_socket->write(frame + json);
}

void DiscordIpc::sendActivity()
{
    QJsonObject arguments{{QStringLiteral("pid"), QCoreApplication::applicationPid()}};
    if (m_activity)
        arguments.insert(QStringLiteral("activity"), toJson(*m_activity));
    const QJsonObject command{
        {QStringLiteral("cmd"), QStringLiteral("SET_ACTIVITY")},
        {QStringLiteral("args"), arguments},
        {QStringLiteral("nonce"), QUuid::createUuid().toString(QUuid::WithoutBraces)},
    };
    send(Frame, QJsonDocument(command).toJson(QJsonDocument::Compact));
}

void DiscordIpc::disconnectLater()
{
    QMetaObject::invokeMethod(m_socket, &QLocalSocket::disconnectFromServer, Qt::QueuedConnection);
}

} // namespace tempest
