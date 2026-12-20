#pragma once

#include <QObject>
#include <QString>

#include <optional>

namespace tempest {

/// What others see that the user is playing.
struct PresenceActivity {
    enum class Kind { Listening, Watching };
    Kind kind = Kind::Listening;
    QString details; ///< The first line, usually the title.
    QString state;   ///< The second line, such as the artist.
    QString imageUrl; ///< Must be public; empty for none.
    qint64 startMs = 0; ///< Since the epoch. Zero while paused.
    qint64 endMs = 0;   ///< Zero if unknown.
    /// Shown as playing a game, which Discord also shows next to the name in
    /// voice channels. Otherwise as listening or watching.
    bool asGame = false;
    bool operator==(const PresenceActivity &) const = default;
};

/// A service such as Discord that shows the activity to the user's friends.
class IPresence : public QObject {
    Q_OBJECT

public:
    using QObject::QObject;

    /// Nothing clears it. Kept and sent again after a reconnect.
    virtual void setActivity(const std::optional<PresenceActivity> &activity) = 0;
    virtual bool isConnected() const = 0;

signals:
    void connectedChanged();
};

} // namespace tempest
