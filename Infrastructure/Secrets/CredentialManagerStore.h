#pragma once

#include "Secrets/ISecretStore.h"

#include <string>

namespace tempest {

/// Stores secrets in Windows Credential Manager as "<service>/<key>".
class CredentialManagerStore final : public ISecretStore {
public:
    explicit CredentialManagerStore(QString service = QStringLiteral("TempestPlayer"));

    SecretReadResult read(const QString &key) const override;
    SecretStatus write(const QString &key, const QString &value) override;
    SecretStatus remove(const QString &key) override;

private:
    std::wstring targetName(const QString &key) const;

    QString m_service;
};

} // namespace tempest
