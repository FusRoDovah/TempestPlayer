#pragma once

#include "Library/IStore.h"

#include <QMutex>
#include <QObject>
#include <QPointer>
#include <QThreadPool>

#include <deque>
#include <functional>
#include <latch>
#include <memory>

namespace tempest {

/// Runs database work away from the UI thread: changes one after another on
/// one thread, queries on another. Must outlive the objects that use it.
class StoreRunner : public QObject {
    Q_OBJECT

public:
    using OpenStore = std::function<std::unique_ptr<IStore>()>;
    using Change = std::function<void(IStore &)>;

    /// Opens one store for each thread, the one for changes first.
    explicit StoreRunner(OpenStore openStore, QObject *parent = nullptr);
    /// Finishes all waiting changes.
    ~StoreRunner() override;

    void write(Change change);

    /// Calls `done` with the result on the UI thread, unless the context was
    /// deleted or the work failed.
    template <typename Work, typename Done>
    void write(QObject *context, Work work, Done done)
    {
        write(reporting(context, std::move(work), std::move(done)));
    }
    template <typename Work, typename Done>
    void query(QObject *context, Work work, Done done)
    {
        runQuery(reporting(context, std::move(work), std::move(done)));
    }

    /// For a long change to call now and then, so that others need not wait
    /// for its end. Not inside a transaction.
    void runWaitingWrites(IStore &store);

    /// Runs the function on the UI thread, from any thread.
    void post(const QPointer<QObject> &context, std::function<void()> function);

signals:
    void failed(const QString &reason);

private:
    template <typename Work, typename Done>
    Change reporting(QObject *context, Work work, Done done)
    {
        return [this, guard = QPointer<QObject>(context), work = std::move(work),
                done = std::move(done)](IStore &store) mutable {
            post(guard, [done, result = work(store)] { done(result); });
        };
    }
    void runQuery(Change query);
    void run(std::unique_ptr<IStore> &store, const Change &work);

    OpenStore m_openStore;
    std::latch m_writerOpened{1};
    QMutex m_mutex;
    std::deque<Change> m_waiting;
    // Each pool has one thread and is the only user of its store.
    std::unique_ptr<IStore> m_writeStore;
    std::unique_ptr<IStore> m_queryStore;
    QThreadPool m_writer;
    QThreadPool m_reader;
};

} // namespace tempest
