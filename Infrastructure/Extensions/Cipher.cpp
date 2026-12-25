#include "Cipher.h"

#include <QCryptographicHash>
#include <QRandomGenerator>

#ifdef Q_OS_WIN
#include <windows.h>
#include <bcrypt.h>
#else
#include <openssl/evp.h>

#include <memory>
#endif

namespace tempest::cipher {
namespace {

constexpr int kBlock = 16;
constexpr int kSaltSize = 8;
constexpr QByteArrayView kSalted("Salted__");

#ifdef Q_OS_WIN
std::optional<QByteArray> run(const QByteArray &input, const QByteArray &key, QByteArray iv, bool encrypting)
{
    if ((key.size() != 16 && key.size() != 24 && key.size() != 32) || iv.size() != kBlock)
        return std::nullopt;
    const auto bytes = [](const QByteArray &data) {
        return reinterpret_cast<PUCHAR>(const_cast<char *>(data.constData()));
    };
    BCRYPT_KEY_HANDLE handle = nullptr;
    if (BCryptGenerateSymmetricKey(BCRYPT_AES_CBC_ALG_HANDLE, &handle, nullptr, 0, bytes(key), ULONG(key.size()), 0) != 0)
        return std::nullopt;
    QByteArray output(input.size() + kBlock, Qt::Uninitialized);
    ULONG length = 0;
    const auto work = encrypting ? &BCryptEncrypt : &BCryptDecrypt;
    const NTSTATUS status = work(handle, bytes(input), ULONG(input.size()), nullptr, reinterpret_cast<PUCHAR>(iv.data()),
                                 ULONG(iv.size()), reinterpret_cast<PUCHAR>(output.data()), ULONG(output.size()), &length,
                                 BCRYPT_BLOCK_PADDING);
    BCryptDestroyKey(handle);
    if (status != 0)
        return std::nullopt;
    output.truncate(length);
    return output;
}
#else
std::optional<QByteArray> run(const QByteArray &input, const QByteArray &key, QByteArray iv, bool encrypting)
{
    const EVP_CIPHER *kind = key.size() == 16 ? EVP_aes_128_cbc()
        : key.size() == 24                    ? EVP_aes_192_cbc()
        : key.size() == 32                    ? EVP_aes_256_cbc()
                                              : nullptr;
    if (!kind || iv.size() != kBlock)
        return std::nullopt;
    const auto bytes = [](const QByteArray &data) { return reinterpret_cast<const unsigned char *>(data.constData()); };
    const std::unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)> context(EVP_CIPHER_CTX_new(), &EVP_CIPHER_CTX_free);
    QByteArray output(input.size() + kBlock, Qt::Uninitialized);
    auto *target = reinterpret_cast<unsigned char *>(output.data());
    int length = 0;
    int rest = 0;
    if (!context || EVP_CipherInit_ex(context.get(), kind, nullptr, bytes(key), bytes(iv), encrypting ? 1 : 0) != 1
        || EVP_CipherUpdate(context.get(), target, &length, bytes(input), int(input.size())) != 1
        || EVP_CipherFinal_ex(context.get(), target + length, &rest) != 1)
        return std::nullopt;
    output.truncate(length + rest);
    return output;
}
#endif

struct KeyAndIv {
    QByteArray key;
    QByteArray iv;
};

/// OpenSSL's way to make a key from a password.
KeyAndIv derive(const QByteArray &password, const QByteArray &salt)
{
    QByteArray result;
    QByteArray last;
    while (result.size() < 32 + kBlock) {
        last = QCryptographicHash::hash(last + password + salt, QCryptographicHash::Md5);
        result += last;
    }
    return {result.first(32), result.sliced(32, kBlock)};
}

} // namespace

std::optional<QByteArray> encrypt(const QByteArray &plain, const QByteArray &key, const QByteArray &iv)
{
    return run(plain, key, iv, true);
}

std::optional<QByteArray> decrypt(const QByteArray &encrypted, const QByteArray &key, const QByteArray &iv)
{
    // Whole blocks, at least one of them for the padding.
    if (encrypted.isEmpty() || encrypted.size() % 16 != 0)
        return std::nullopt;
    return run(encrypted, key, iv, false);
}

QByteArray encryptWithPassword(const QByteArray &plain, const QByteArray &password)
{
    QByteArray salt(kSaltSize, Qt::Uninitialized);
    for (char &c : salt)
        c = char(QRandomGenerator::system()->bounded(256));
    const KeyAndIv with = derive(password, salt);
    return (kSalted.toByteArray() + salt + run(plain, with.key, with.iv, true).value_or(QByteArray())).toBase64();
}

std::optional<QByteArray> decryptWithPassword(const QByteArray &encrypted, const QByteArray &password)
{
    const QByteArray data = QByteArray::fromBase64(encrypted);
    if (!data.startsWith(kSalted) || data.size() < kSalted.size() + kSaltSize)
        return std::nullopt;
    const KeyAndIv with = derive(password, data.sliced(kSalted.size(), kSaltSize));
    return run(data.sliced(kSalted.size() + kSaltSize), with.key, with.iv, false);
}

} // namespace tempest::cipher
