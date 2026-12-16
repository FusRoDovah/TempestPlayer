#include "EngineContract.h"
#include "Support/FakePlaybackEngine.h"

#include <QTimer>

std::unique_ptr<tempest::IPlaybackEngine> makeEngine()
{
    auto engine = std::make_unique<tempest::FakePlaybackEngine>();
    auto *timer = new QTimer(engine.get());
    QObject::connect(timer, &QTimer::timeout, engine.get(), [e = engine.get()] { e->advance(20); });
    timer->start(20);
    return engine;
}
