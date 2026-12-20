#include "PlaybackSwitch.h"

namespace tempest {

PlaybackSwitch::PlaybackSwitch(IPlaybackEngine &main, IPlaybackEngine &special, IsSpecial isSpecial, QObject *parent)
    : IPlaybackEngine(parent), m_main(main), m_special(special), m_isSpecial(std::move(isSpecial)), m_active(&main)
{
    forward(main);
    forward(special);
    connect(&main, &IPlaybackEngine::audioDevicesChanged, this, &IPlaybackEngine::audioDevicesChanged);
}

void PlaybackSwitch::forward(IPlaybackEngine &engine)
{
    const auto connectActive = [&]<typename... Args>(void (IPlaybackEngine::*changed)(Args...)) {
        connect(&engine, changed, this, [this, &engine, changed](Args... args) {
            if (&engine == m_active)
                emit(this->*changed)(args...);
        });
    };
    connectActive(&IPlaybackEngine::stateChanged);
    connectActive(&IPlaybackEngine::positionChanged);
    connectActive(&IPlaybackEngine::durationChanged);
    connectActive(&IPlaybackEngine::hasVideoChanged);
    connectActive(&IPlaybackEngine::titleChanged);
    connectActive(&IPlaybackEngine::tracksChanged);
    connectActive(&IPlaybackEngine::chaptersChanged);
    connectActive(&IPlaybackEngine::subtitlesRejected);
    connectActive(&IPlaybackEngine::screenshotTaken);
    connectActive(&IPlaybackEngine::advanced);
    connectActive(&IPlaybackEngine::finished);
    connectActive(&IPlaybackEngine::errorOccurred);
}

void PlaybackSwitch::load(const QUrl &source, const LoadOptions &options)
{
    IPlaybackEngine &engine = m_isSpecial(source) ? m_special : m_main;
    if (&engine != m_active) {
        // While it is still active, so that everyone hears that its item is gone.
        m_active->stop();
        m_active = &engine;
    }
    engine.load(source, options);
}

void PlaybackSwitch::setNext(const std::optional<QUrl> &source)
{
    // Changing engines takes a new load(), which follows after finished().
    const bool sameEngine = source && (m_isSpecial(*source) ? &m_special : &m_main) == m_active;
    m_active->setNext(sameEngine ? source : std::nullopt);
}

void PlaybackSwitch::setVolume(double volume)
{
    m_main.setVolume(volume);
    m_special.setVolume(volume);
}

void PlaybackSwitch::setSpeed(double speed)
{
    m_main.setSpeed(speed);
    m_special.setSpeed(speed);
}

} // namespace tempest
