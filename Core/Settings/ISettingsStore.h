#pragma once

#include <QJsonValue>
#include <QString>

namespace tempest {

/// Non-secret application preferences, addressed by dotted keys such as
/// "playback.volume".
class ISettingsStore {
public:
    virtual ~ISettingsStore() = default;

    virtual QJsonValue value(const QString &key, const QJsonValue &fallback = {}) const = 0;
    virtual void setValue(const QString &key, const QJsonValue &value) = 0;
    virtual void remove(const QString &key) = 0;

    /// Writes pending changes. Returns false if they could not be saved.
    virtual bool save() = 0;
};

} // namespace tempest
