#pragma once

#include <QObject>

#include <functional>

namespace tempest {

class PlaybackController;

/// Keeps the display from switching off while a video plays.
class DisplayKeeper : public QObject {
public:
    using KeepOn = std::function<void(bool on)>;

    /// The player must outlive this object.
    DisplayKeeper(PlaybackController &player, KeepOn keepOn, QObject *parent = nullptr);
    ~DisplayKeeper() override;

private:
    void set(bool on);

    KeepOn m_keepOn;
    bool m_on = false;
};

} // namespace tempest
