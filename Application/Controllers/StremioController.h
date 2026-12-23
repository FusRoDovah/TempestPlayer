#pragma once

#include "Extensions/IExtensionHost.h"

#include <QObject>
#include <QVariant>

#include <optional>

namespace tempest {

/// The page of the Stremio plugin: which addons are installed, adding them by
/// the address of their manifest, and removing them. What they list shows in
/// Browse Online, through the ExtensionController.
class StremioController : public QObject {
    Q_OBJECT
    /// A list of {id, name, description, version, logo, address, types,
    /// provides, catalogs, adult, configureUrl}, in the order they were added,
    /// which is also the order of their streams. types and provides are lists
    /// of words, such as "Films" and "Streams"; configureUrl is empty if the
    /// addon cannot be set up.
    Q_PROPERTY(QVariantList addons READ addons NOTIFY addonsChanged)
    Q_PROPERTY(int count READ count NOTIFY addonsChanged)
    /// While an addon is added or the addons are read again.
    Q_PROPERTY(bool busy READ isBusy NOTIFY addonsChanged)
    /// Why the addon added last could not be; empty otherwise.
    Q_PROPERTY(QString error READ error NOTIFY addonsChanged)

public:
    /// The host must outlive the controller.
    explicit StremioController(IExtensionHost &addons, QObject *parent = nullptr);

    QVariantList addons() const;
    int count() const { return int(m_host.installed().size()); }
    bool isBusy() const { return m_busy > 0; }
    QString error() const { return m_error; }

    /// Takes the address of a manifest, also a stremio:// link or one without
    /// /manifest.json. Returns false if the text is no address.
    Q_INVOKABLE bool add(const QString &text);
    Q_INVOKABLE void remove(const QString &id);
    /// Reads the manifests again, for what changed in the addons.
    Q_INVOKABLE void refresh();

    /// Nothing if the text names no addon.
    static std::optional<QUrl> manifestAddress(const QString &text);

signals:
    void addonsChanged();
    void notice(const QString &text);

private:
    IExtensionHost &m_host;
    int m_busy = 0;
    QString m_error;
};

} // namespace tempest
