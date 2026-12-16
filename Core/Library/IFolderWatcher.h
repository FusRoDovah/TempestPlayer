#pragma once

#include <QObject>
#include <QStringList>

namespace tempest {

/// Reports that something below a folder changed. Only a hint: changes can be
/// missed, for example on network drives, so regular scans are still needed.
class IFolderWatcher : public QObject {
    Q_OBJECT

public:
    using QObject::QObject;

    /// Replaces the watched folders. Skips folders that cannot be watched.
    virtual void watch(const QStringList &folders) = 0;

signals:
    void changed();
};

} // namespace tempest
