#include "CredentialManagerStore.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <wincred.h>

namespace tempest {
namespace {

SecretStatus lastErrorStatus()
{
    return GetLastError() == ERROR_NOT_FOUND ? SecretStatus::NotFound : SecretStatus::Failed;
}

} // namespace

CredentialManagerStore::CredentialManagerStore(QString service) : m_service(std::move(service)) {}

std::wstring CredentialManagerStore::targetName(const QString &key) const
{
    return (m_service + u'/' + key).toStdWString();
}

SecretReadResult CredentialManagerStore::read(const QString &key) const
{
    PCREDENTIALW credential = nullptr;
    if (!CredReadW(targetName(key).c_str(), CRED_TYPE_GENERIC, 0, &credential))
        return {lastErrorStatus(), {}};

    const QString value =
        QString::fromUtf8(reinterpret_cast<const char *>(credential->CredentialBlob),
                          static_cast<qsizetype>(credential->CredentialBlobSize));
    CredFree(credential);
    return {SecretStatus::Ok, value};
}

SecretStatus CredentialManagerStore::write(const QString &key, const QString &value)
{
    QByteArray blob = value.toUtf8();
    if (blob.size() > CRED_MAX_CREDENTIAL_BLOB_SIZE)
        return SecretStatus::TooLarge;

    std::wstring target = targetName(key);
    std::wstring user = m_service.toStdWString();
    CREDENTIALW credential{};
    credential.Type = CRED_TYPE_GENERIC;
    credential.TargetName = target.data();
    credential.UserName = user.data();
    credential.CredentialBlob = reinterpret_cast<LPBYTE>(blob.data());
    credential.CredentialBlobSize = static_cast<DWORD>(blob.size());
    credential.Persist = CRED_PERSIST_LOCAL_MACHINE;

    const bool ok = CredWriteW(&credential, 0);
    const SecretStatus status = ok ? SecretStatus::Ok : lastErrorStatus();
    SecureZeroMemory(blob.data(), static_cast<SIZE_T>(blob.size()));
    return status;
}

SecretStatus CredentialManagerStore::remove(const QString &key)
{
    return CredDeleteW(targetName(key).c_str(), CRED_TYPE_GENERIC, 0) ? SecretStatus::Ok
                                                                      : lastErrorStatus();
}

} // namespace tempest
