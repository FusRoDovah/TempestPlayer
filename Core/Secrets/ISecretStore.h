#pragma once

#include <QString>

namespace tempest {

enum class SecretStatus {
    Ok,
    NotFound,
    TooLarge, ///< The value exceeds what the platform store accepts.
    Failed,
};

struct SecretReadResult {
    SecretStatus status = SecretStatus::Failed;
    QString value;
};

/// Stores tokens and session keys in the platform's protected storage.
/// Secrets must never be written to settings, the database or logs.
class ISecretStore {
public:
    virtual ~ISecretStore() = default;

    virtual SecretReadResult read(const QString &key) const = 0;
    virtual SecretStatus write(const QString &key, const QString &value) = 0;
    virtual SecretStatus remove(const QString &key) = 0;
};

} // namespace tempest
