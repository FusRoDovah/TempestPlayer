#pragma once

#include <QByteArray>

#include <optional>

/// AES in CBC mode with PKCS #7 padding, as scripts use it.
namespace tempest::cipher {

/// Nothing if the key or the data is no good.
std::optional<QByteArray> encrypt(const QByteArray &plain, const QByteArray &key, const QByteArray &iv);
std::optional<QByteArray> decrypt(const QByteArray &encrypted, const QByteArray &key, const QByteArray &iv);

/// CryptoJS.AES with a password. The encrypted text is Base64.
QByteArray encryptWithPassword(const QByteArray &plain, const QByteArray &password);
std::optional<QByteArray> decryptWithPassword(const QByteArray &encrypted, const QByteArray &password);

} // namespace tempest::cipher
