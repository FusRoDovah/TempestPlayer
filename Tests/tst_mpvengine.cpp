#include "EngineContract.h"
#include "MpvPlaybackEngine.h"

std::unique_ptr<tempest::IPlaybackEngine> makeEngine()
{
    return std::make_unique<tempest::MpvPlaybackEngine>(tempest::createMpv(tempest::MpvMode::Headless));
}
