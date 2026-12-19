#pragma once

#include "Presence/IPresence.h"

#include <QTimer>

class QLocalSocket;

namespace tempest {

/// Talks to the Discord app on this computer through its local pipe, the way
/// Discord's Rich Presence documentation describes. Needs no login: Discord
/// shows the activity for whoever is signed in there. Tries again now and then
/// while Discord is closed.
class DiscordIpc : public IPresence {
    Q_OBJECT

public:
    /// The pipes are named prefix0 through prefix9.
    explicit DiscordIpc(QString applicationId, QString pipePrefix = QStringLiteral("discord-ipc-"),
                        QObject *parent = nullptr);
    ~DiscordIpc() override;

    void setActivity(const std::optional<PresenceActivity> &activity) override;
    bool isConnected() const override { return m_ready; }

    /// While off, nothing connects; switching off closes the connection.
    void setEnabled(bool enabled);

private:
    void connectNext();
    void read();
    void send(quint32 opcode, const QByteArray &json);
    void sendActivity();
    void disconnectLater();

    const QString m_applicationId;
    const QString m_pipePrefix;
    QLocalSocket *m_socket;
    QTimer m_retry;
    QByteArray m_buffer;
    std::optional<PresenceActivity> m_activity;
    int m_pipe = 0;
    bool m_enabled = false;
    bool m_ready = false;
};

} // namespace tempest
