#pragma once

#include "Extensions/IExtensionHost.h"

#include <QDir>
#include <QHash>
#include <QObject>

#include <memory>

class QNetworkAccessManager;

namespace tempest {

/// Addons in the format of the Stremio app: servers that answer for a few
/// resources (catalog, meta, stream, subtitles) in JSON. They take the place
/// of extensions, so the extension pages work with them as they are:
///   getPopular(page), getLatestUpdates(page), search(query, page): the
///       addon's catalogs, one of each type, as {list: [{name, imageUrl,
///       link}], hasNextPage}. A link is "type/id".
///   getDetail(link): the details from the first addon that has them, with
///       the episodes of a series, or the film as the only one.
///   getVideoList(link): the streams of every installed addon that has some,
///       with the subtitles of the addons that offer those.
/// The list of addons is kept in a file in a folder.
class StremioAddons : public QObject, public IExtensionHost {
    Q_OBJECT

public:
    using Downloaded = std::function<void(const QByteArray &data, const QString &error)>;
    /// How addresses are read. Without one, from the internet.
    using Fetch = std::function<void(const QUrl &address, Downloaded done)>;

    /// Without a folder, nothing is kept.
    explicit StremioAddons(const QString &folder, Fetch fetch = {}, QObject *parent = nullptr);
    ~StremioAddons() override;

    /// In the order they were added, which is also the order of their streams.
    QList<ExtensionInfo> installed() const override;
    /// Reads the manifest of the addon at this address: an index of one.
    void fetchIndex(const QUrl &manifest, IndexDone done) override;
    void install(const ExtensionInfo &addon, InstallDone done) override;
    QString saveOwn(const ExtensionInfo &, const QString &) override { return tr("Stremio addons cannot be written here."); }
    QString script(const QString &) const override { return {}; }
    void remove(const QString &id) override;
    void call(const QString &id, const QString &method, const QJsonArray &arguments, CallDone done) override;
    QJsonObject options(const QString &) const override { return {}; }
    void setOption(const QString &, const QString &, const QJsonValue &) override {}

    /// False only if a title surely is no anime.
    static bool mayBeAnime(const QString &id, const QStringList &genres, const QString &country);
    /// The addon a manifest describes, or an error.
    static std::optional<ExtensionInfo> readManifest(const QByteArray &json, const QUrl &address, QString *error = nullptr);
    /// Whether an addon answers for this resource, such as "stream", for this
    /// type and ID.
    static bool provides(const QJsonObject &manifest, const QString &resource, const QString &type, const QString &id);

private:
    struct Catalog {
        QString type;
        QString id;
        bool canSkip = false;
    };
    enum class Listing { Browse, Search };

    void load();
    void save() const;
    const ExtensionInfo *find(const QString &id) const;
    /// Where the resources of an addon are, such as "https://a.example".
    static QString baseOf(const ExtensionInfo &addon);
    static QUrl resourceAddress(const ExtensionInfo &addon, const QString &resource, const QString &type, const QString &id,
                                const QStringList &extra = {});
    static QList<Catalog> catalogs(const QJsonObject &manifest, Listing listing);
    void list(const ExtensionInfo &addon, Listing listing, const QString &query, int page, CallDone done);
    void detail(const ExtensionInfo &addon, const QString &link, CallDone done);
    void videos(const QString &link, CallDone done);
    void fetchJson(const QUrl &address, std::function<void(const QJsonObject &answer, const QString &error)> done);
    void download(const QUrl &address, Downloaded done);
    /// Answers after the caller has returned, as running scripts do.
    void answerLater(CallDone done, const QJsonValue &result, const QString &error = {});

    const QString m_file;
    Fetch m_fetch;
    QNetworkAccessManager *m_network = nullptr;
    QList<ExtensionInfo> m_addons;
    /// What catalogs listed, by link, for titles no addon has details of.
    QHash<QString, QJsonObject> m_previews;
    /// How many titles the first page of a catalog had, by catalog and query.
    QHash<QString, int> m_pageSizes;
    /// Ends answers that arrive after the host is gone.
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);
};

} // namespace tempest
