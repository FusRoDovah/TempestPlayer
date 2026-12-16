#include "DisplayKeeper.h"

#include "Controllers/PlaybackController.h"

namespace tempest {

DisplayKeeper::DisplayKeeper(PlaybackController &player, KeepOn keepOn, QObject *parent)
    : QObject(parent), m_keepOn(std::move(keepOn))
{
    const auto update = [this, &player] { set(player.hasVideo() && player.isPlaying()); };
    connect(&player, &PlaybackController::stateChanged, this, update);
    connect(&player, &PlaybackController::hasVideoChanged, this, update);
}

DisplayKeeper::~DisplayKeeper()
{
    set(false);
}

void DisplayKeeper::set(bool on)
{
    if (on == m_on)
        return;
    m_on = on;
    m_keepOn(on);
}

} // namespace tempest
