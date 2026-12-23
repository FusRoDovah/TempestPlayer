#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QUrl>

#include <functional>

namespace tempest {

/// A script that lists the content of a website or server, in the format of
/// the Mangayomi app.
struct ExtensionInfo {
    QString id;
    QString name;
    QString language; ///< Of the content, such as "en" or "all".
    QString version;
    QString website;
    QString icon;
    QUrl code;
    bool adult = false;
    bool own = false;  ///< Written by the user.
    QJsonObject entry; ///< As the repository lists it.
    bool operator==(const ExtensionInfo &) const = default;
};

struct ExtensionIndex {
    QList<ExtensionInfo> extensions;
    /// Entries that cannot run here: for manga and novels, or not written in
    /// JavaScript.
    int unsupported = 0;
};

/// The IDs of Stremio addons start with this; those of Mangayomi extensions
/// are numbers.
inline const QString kStremioPrefix = QStringLiteral("stremio:");
inline bool isStremioAddon(const QString &id)
{
    return id.startsWith(kStremioPrefix);
}

/// Installs and runs extensions. Results arrive through the callbacks, on the
/// thread the host lives in. An empty error means success.
class IExtensionHost {
public:
    using IndexDone = std::function<void(const ExtensionIndex &index, const QString &error)>;
    using InstallDone = std::function<void(const QString &error)>;
    using CallDone = std::function<void(const QJsonValue &result, const QString &error)>;

    virtual ~IExtensionHost() = default;

    virtual QList<ExtensionInfo> installed() const = 0;
    virtual void fetchIndex(const QUrl &repository, IndexDone done) = 0;
    /// Also replaces an installed version.
    virtual void install(const ExtensionInfo &extension, InstallDone done) = 0;
    /// Saves what the user wrote, also in place of an earlier version. Returns
    /// an error, or nothing.
    virtual QString saveOwn(const ExtensionInfo &extension, const QString &script) = 0;
    /// The script of an installed extension.
    virtual QString script(const QString &id) const = 0;
    /// Forgets its settings as well.
    virtual void remove(const QString &id) = 0;

    /// Calls a method of an installed extension, or reads a property.
    virtual void call(const QString &id, const QString &method, const QJsonArray &arguments, CallDone done) = 0;
    /// What the user changed, by key.
    virtual QJsonObject options(const QString &id) const = 0;
    virtual void setOption(const QString &id, const QString &key, const QJsonValue &value) = 0;
};

} // namespace tempest
