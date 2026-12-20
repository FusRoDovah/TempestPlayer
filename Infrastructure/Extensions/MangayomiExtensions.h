#pragma once

#include "Extensions/IExtensionHost.h"

#include <QDir>
#include <QMap>
#include <QObject>
#include <QThread>

#include <atomic>

class QNetworkAccessManager;

namespace tempest {

class ScriptRuntime;

/// Extensions in the format of the Mangayomi app, kept as files in a folder.
/// Runs those that are written in JavaScript and list videos.
class MangayomiExtensions : public QObject, public IExtensionHost {
    Q_OBJECT

public:
    explicit MangayomiExtensions(const QString &folder, QObject *parent = nullptr);
    ~MangayomiExtensions() override;

    QList<ExtensionInfo> installed() const override;
    void fetchIndex(const QUrl &repository, IndexDone done) override;
    void install(const ExtensionInfo &extension, InstallDone done) override;
    QString saveOwn(const ExtensionInfo &extension, const QString &script) override;
    QString script(const QString &id) const override;
    void remove(const QString &id) override;
    void call(const QString &id, const QString &method, const QJsonArray &arguments, CallDone done) override;
    QJsonObject options(const QString &id) const override;
    void setOption(const QString &id, const QString &key, const QJsonValue &value) override;

    /// Nothing if this is no repository index.
    static std::optional<ExtensionIndex> readIndex(const QByteArray &json, const QUrl &address);

private:
    struct Installed {
        ExtensionInfo info;
        QByteArray code;
        QJsonObject options; ///< Chosen by the user.
        QJsonObject stored;  ///< By the script itself.
    };
    using Downloaded = std::function<void(const QByteArray &data, const QString &error)>;

    void readFolder();
    /// Returns an error, or nothing.
    QString keep(const ExtensionInfo &extension, const QByteArray &code);
    void download(const QUrl &address, qint64 largest, Downloaded done);
    bool save(const Installed &extension) const;
    void saveSettings(const QString &id) const;
    /// The script starts again with the next call.
    void unload(const QString &id);
    QString path(const QString &id, const char *ending) const;

    const QDir m_folder;
    QMap<QString, Installed> m_installed;
    QNetworkAccessManager *m_network;

    std::atomic_bool m_stopping = false;
    QThread m_thread;
    /// Lives in the thread and is the parent of all runtimes.
    QObject *m_scripts;
};

} // namespace tempest
