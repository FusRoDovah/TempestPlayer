#include "StoreRunner.h"

#include <QMutexLocker>
#include <QScopeGuard>

namespace tempest {

StoreRunner::StoreRunner(OpenStore openStore, QObject *parent) : QObject(parent), m_openStore(std::move(openStore))
{
    m_writer.setMaxThreadCount(1);
    m_reader.setMaxThreadCount(1);
    // Opening may create or upgrade the database; queries wait for that.
    m_writer.start([this] {
        const auto opened = qScopeGuard([this] { m_writerOpened.count_down(); });
        run(m_writeStore, [](IStore &) {});
    });
    m_reader.start([this] { m_writerOpened.wait(); });
}

StoreRunner::~StoreRunner()
{
    m_writer.waitForDone();
    m_reader.waitForDone();
}

void StoreRunner::write(Change change)
{
    {
        const QMutexLocker lock(&m_mutex);
        m_waiting.push_back(std::move(change));
    }
    m_writer.start([this] {
        run(m_writeStore, [this](IStore &store) { runWaitingWrites(store); });
    });
}

void StoreRunner::runWaitingWrites(IStore &store)
{
    for (;;) {
        Change change;
        {
            const QMutexLocker lock(&m_mutex);
            if (m_waiting.empty())
                return;
            change = std::move(m_waiting.front());
            m_waiting.pop_front();
        }
        // One failed change must not take the others down with it.
        try {
            change(store);
        } catch (const std::exception &error) {
            post(this, [this, reason = QString::fromUtf8(error.what())] { emit failed(reason); });
        }
    }
}

void StoreRunner::runQuery(Change query)
{
    m_reader.start([this, query = std::move(query)] { run(m_queryStore, query); });
}

void StoreRunner::run(std::unique_ptr<IStore> &store, const Change &work)
{
    try {
        if (!store)
            store = m_openStore();
        work(*store);
    } catch (const std::exception &error) {
        post(this, [this, reason = QString::fromUtf8(error.what())] { emit failed(reason); });
    }
}

void StoreRunner::post(const QPointer<QObject> &context, std::function<void()> function)
{
    QMetaObject::invokeMethod(this, [context, function = std::move(function)] {
        if (context)
            function();
    }, Qt::QueuedConnection);
}

} // namespace tempest
