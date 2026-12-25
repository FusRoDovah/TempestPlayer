#include "AndroidKeyStore.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJniObject>
#include <QSaveFile>

namespace tempest {
namespace {

/// Empty if it failed.
QString callJava(const char *method, const QString &text)
{
    const QJniObject result = QJniObject::callStaticObjectMethod(
        "io/github/fusrodovah/tempestplayer/Secrets", method, "(Ljava/lang/String;)Ljava/lang/String;",
        QJniObject::fromString(text).object<jstring>());
    return result.isValid() ? result.toString() : QString();
}

} // namespace

AndroidKeyStore::AndroidKeyStore(QString folder)
    : m_folder(std::move(folder))
{
}

QString AndroidKeyStore::pathFor(const QString &key) const
{
    return QDir(m_folder).filePath(QString::fromLatin1(QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Sha256).toHex()));
}

SecretReadResult AndroidKeyStore::read(const QString &key) const
{
    QFile file(pathFor(key));
    if (!file.exists())
        return {SecretStatus::NotFound, {}};
    if (!file.open(QIODevice::ReadOnly))
        return {SecretStatus::Failed, {}};
    const QString value = callJava("decrypt", QString::fromLatin1(file.readAll()));
    return value.isEmpty() ? SecretReadResult{SecretStatus::Failed, {}} : SecretReadResult{SecretStatus::Ok, value};
}

SecretStatus AndroidKeyStore::write(const QString &key, const QString &value)
{
    if (value.isEmpty())
        return remove(key);
    const QByteArray data = callJava("encrypt", value).toLatin1();
    if (data.isEmpty() || !QDir().mkpath(m_folder))
        return SecretStatus::Failed;
    QSaveFile file(pathFor(key));
    return file.open(QIODevice::WriteOnly) && file.write(data) == data.size() && file.commit() ? SecretStatus::Ok : SecretStatus::Failed;
}

SecretStatus AndroidKeyStore::remove(const QString &key)
{
    const QString path = pathFor(key);
    if (!QFile::exists(path))
        return SecretStatus::NotFound;
    return QFile::remove(path) ? SecretStatus::Ok : SecretStatus::Failed;
}

} // namespace tempest
