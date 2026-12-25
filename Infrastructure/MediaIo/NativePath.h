#pragma once

#include <QDir>
#include <QString>

#include <string>

namespace tempest {

#ifdef Q_OS_WIN
/// For Windows functions and TagLib: long paths need a prefix.
inline std::wstring nativePath(const QString &path)
{
    QString native = QDir::toNativeSeparators(path);
    if (native.size() >= 248 && !native.startsWith(QLatin1String("\\\\?\\"))) {
        native = native.startsWith(QLatin1String("\\\\"))
            ? QStringLiteral("\\\\?\\UNC\\") + native.sliced(2)
            : QStringLiteral("\\\\?\\") + native;
    }
    return native.toStdWString();
}
#else
/// For TagLib.
inline std::string nativePath(const QString &path)
{
    return path.toStdString();
}
#endif

} // namespace tempest
