#include "Playback/IPlaybackEngine.h"

namespace tempest {

IPlaybackEngine::IPlaybackEngine(QObject *parent) : QObject(parent) {}
IPlaybackEngine::~IPlaybackEngine() = default;

} // namespace tempest
