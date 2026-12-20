#pragma once

#include "Presence/ICoverFinder.h"
#include "Presence/IPresence.h"
#include "Settings/ISettingsStore.h"

#include <QElapsedTimer>
#include <QHash>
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
    /// Looks for a song's cover on the internet, for Discord to show.
    Q_PROPERTY(bool findCovers READ findsCovers WRITE setFindCovers NOTIFY settingsChanged)
    /// Appears as a game, so that Discord shows it in voice channels as well.
    Q_PROPERTY(bool asGame READ isGame WRITE setAsGame NOTIFY settingsChanged)
    Q_PROPERTY(bool connected READ isConnected NOTIFY connectedChanged)

public:
    using Clock = std::function<qint64()>;
    using Switch = std::function<void(bool enabled)>;

    /// All must outlive the controller. The switch turns the connection on and
    /// off. The clock gives milliseconds since the epoch.
    PresenceController(PlaybackController &player, IPresence &presence, ISettingsStore &settings, Switch connect,
                       Clock clock = {}, ICoverFinder *covers = nullptr, QObject *parent = nullptr);

    bool isEnabled() const { return m_enabled; }
    bool hidesTitles() const { return m_hideTitles; }
    bool findsCovers() const { return m_findCovers; }
    bool isGame() const { return m_asGame; }
    bool isConnected() const { return m_presence.isConnected(); }

    void setEnabled(bool enabled);
    void setHideTitles(bool hide);
    void setFindCovers(bool find);
    void setAsGame(bool asGame);

    /// What is playing, if it is an episode of a series.
    struct Episode {
        QString series;
        QString text;     ///< For example "Episode 5 of 24".
        QString imageUrl; ///< Must be public; empty for none.
        bool operator==(const Episode &) const = default;
    };
    void setEpisode(const std::optional<Episode> &episode);

    /// What would be shown now.
    std::optional<PresenceActivity> activity() const;

signals:
    void settingsChanged();
    void connectedChanged();

private:
    void update();
    void followPosition();
    QString coverKey() const;
    void findCover();
    void send();

    PlaybackController &m_player;
    IPresence &m_presence;
    ISettingsStore &m_settings;
    Switch m_connect;
    Clock m_clock;
    ICoverFinder *m_covers;
    bool m_enabled = false;
    bool m_hideTitles = false;
    bool m_asGame = true;
    bool m_findCovers = true;
    std::optional<Episode> m_episode;
    QHash<QString, QString> m_found; ///< Addresses by song; empty if there is none.
    QString m_searching;
    std::optional<PresenceActivity> m_sent;
    bool m_hasSent = true; ///< Discord starts out showing nothing.
    QElapsedTimer m_sinceSent;
    QTimer m_later;
    qint64 m_expectedStartMs = 0;
};

} // namespace tempest
