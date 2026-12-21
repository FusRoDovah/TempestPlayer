#include "JsonSettingsStore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>

namespace tempest {
namespace {

constexpr int kFormatVersion = 1;
const QString kVersionKey = QStringLiteral("version");
const QString kValuesKey = QStringLiteral("values");

} // namespace

JsonSettingsStore::JsonSettingsStore(QString filePath) : m_filePath(std::move(filePath)) {}

JsonSettingsStore::LoadStatus JsonSettingsStore::load()
{
    m_values = {};
    m_canSave = true;

    QFile file(m_filePath);
    if (!file.exists())
        return LoadStatus::NoFile;
    if (!file.open(QIODevice::ReadOnly)) {
        m_canSave = false;
        return LoadStatus::Unreadable;
    }
    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    file.close();

    if (root.value(kVersionKey).toInt() == kFormatVersion && root.value(kValuesKey).isObject()) {
        m_values = root.value(kValuesKey).toObject();
        return LoadStatus::Loaded;
    }

    // Corrupt, or written by a newer version. Keep a copy before starting over.
    const QString badPath = m_filePath + QStringLiteral(".bad");
    QFile::remove(badPath);
    if (!QFile::rename(m_filePath, badPath)) {
        m_canSave = false;
        return LoadStatus::Unreadable;
    }
    return LoadStatus::Recovered;
}

QJsonValue JsonSettingsStore::value(const QString &key, const QJsonValue &fallback) const
{
    const auto it = m_values.constFind(key);
    return it == m_values.constEnd() ? fallback : *it;
}

void JsonSettingsStore::setValue(const QString &key, const QJsonValue &value)
{
    m_values.insert(key, value);
}

void JsonSettingsStore::remove(const QString &key)
{
    m_values.remove(key);
}

bool JsonSettingsStore::save()
{
    // Without a file the values only live in memory, as tests use them.
    if (!m_canSave || m_filePath.isEmpty() || !QDir().mkpath(QFileInfo(m_filePath).absolutePath()))
        return false;

    QSaveFile file(m_filePath);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    const QJsonObject root{{kVersionKey, kFormatVersion}, {kValuesKey, m_values}};
    file.write(QJsonDocument(root).toJson());
    return file.commit();
}

} // namespace tempest
