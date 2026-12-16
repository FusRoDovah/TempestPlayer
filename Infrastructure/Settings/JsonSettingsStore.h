#pragma once

#include "Settings/ISettingsStore.h"

#include <QJsonObject>

namespace tempest {

/// Keeps settings in one JSON file and replaces that file atomically.
class JsonSettingsStore final : public ISettingsStore {
public:
    enum class LoadStatus {
        Loaded,
        NoFile,     ///< First start; defaults apply.
        Recovered,  ///< The file was unusable and was kept as "<name>.bad".
        Unreadable, ///< The file exists but cannot be read; save() is refused.
    };

    explicit JsonSettingsStore(QString filePath);

    LoadStatus load();

    QJsonValue value(const QString &key, const QJsonValue &fallback = {}) const override;
    void setValue(const QString &key, const QJsonValue &value) override;
    void remove(const QString &key) override;
    bool save() override;

private:
    QString m_filePath;
    QJsonObject m_values;
    bool m_canSave = true;
};

} // namespace tempest
