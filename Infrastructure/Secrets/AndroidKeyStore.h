#pragma once

#include "Secrets/ISecretStore.h"

namespace tempest {

/// Stores secrets as files of this app, encrypted with a key that Android's
/// key store never hands out. See Secrets.java.
class AndroidKeyStore final : public ISecretStore {
public:
    explicit AndroidKeyStore(QString folder);

    SecretReadResult read(const QString &key) const override;
    SecretStatus write(const QString &key, const QString &value) override;
    SecretStatus remove(const QString &key) override;

private:
    QString pathFor(const QString &key) const;

    QString m_folder;
};

} // namespace tempest
