#pragma once

#include "Services/StoreRunner.h"

#include <latch>

namespace tempest {

/// Returns once everything written so far is in the store. Queries run on another
/// thread, so what reads right after a write could otherwise find half of it.
inline void waitForWrites(StoreRunner &runner)
{
    std::latch written{1};
    runner.write([&written](IStore &) { written.count_down(); });
    written.wait();
}

} // namespace tempest
