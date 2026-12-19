#pragma once

#include "Presence/IPresence.h"
#include "Settings/ISettingsStore.h"

#include <QElapsedTimer>
#include <QTimer>

#include <functional>

namespace tempest {

class PlaybackController;

/// Shows on Discord what is playing, if the user wants that.
class PresenceController : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool enabled READ isEnabled WRITE setEnabled NOTIFY settingsChanged)
    /// Shows only "Listening to music" or "Watching a video".
    Q_PROPERTY(bool hideTitles READ hidesTitles WRITE setHideTitles NOTIFY settingsChanged)
    Q_PROPERTY(bool connected READ isConnected NOTIFY connectedChanged)

public:
    using Clock = std::function<qint64()>;
    using Switch = std::function<void(bool enabled)>;

    /// All must outlive the controller. The switch turns the connection on and
    /// off. The clock gives milliseconds since the epoch.
    PresenceController(PlaybackController &player, IPresence &presence, ISettingsStore &settings, Switch connect,
                       Clock clock = {}, QObject *parent = nullptr);

    bool isEnabled() const { return m_enabled; }
    bool hidesTitles() const { return m_hideTitles; }
    bool isConnected() const { return m_presence.isConnected(); }

    void setEnabled(bool enabled);
    void setHideTitles(bool hide);

    /// What would be shown now.
    std::optional<PresenceActivity> activity() const;

signals:
    void settingsChanged();
    void connectedChanged();

private:
    void update();
    void followPosition();
    void send();

    PlaybackController &m_player;
    IPresence &m_presence;
    ISettingsStore &m_settings;
    Switch m_connect;
    Clock m_clock;
    bool m_enabled = false;
    bool m_hideTitles = false;
    std::optional<PresenceActivity> m_sent;
    bool m_hasSent = true; ///< Discord starts out showing nothing.
    QElapsedTimer m_sinceSent;
    QTimer m_later;
    qint64 m_expectedStartMs = 0;
};

} // namespace tempest
