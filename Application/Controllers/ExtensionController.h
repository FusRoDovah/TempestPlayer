#pragma once

#include "Extensions/IExtensionHost.h"
#include "Playback/StreamRequest.h"

#include <QAbstractListModel>
#include <QMap>
#include <QObject>
#include <QVariant>

#include <optional>

namespace tempest {

class ISettingsStore;

/// What an extension lists: films or series.
struct CatalogItem {
    QString title;
    QString link; ///< Only the extension knows what it means.
    QString cover;
};

class CatalogModel : public QAbstractListModel {
    Q_OBJECT

public:
    using QAbstractListModel::QAbstractListModel;

    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : int(m_items.size()); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    const QList<CatalogItem> &items() const { return m_items; }
    void clear();
    void append(const QList<CatalogItem> &items);

private:
    QList<CatalogItem> m_items;
};

/// Two pages: the one to manage extensions and their repositories, and the one
/// to look around in what an installed extension lists and to play it.
class ExtensionController : public QObject {
    Q_OBJECT
    // Managing
    /// A list of {address, name, title, isFile, error, unsupported, count,
    /// installed}: count is how many it offers, installed how many of those are.
    Q_PROPERTY(QVariantList repositories READ repositories NOTIFY catalogChanged)
    /// A list of {id, name, language, version, website, icon, adult, installed,
    /// update, busy, own}. Installed ones come first.
    Q_PROPERTY(QVariantList extensions READ extensions NOTIFY catalogChanged)
    Q_PROPERTY(int installedCount READ installedCount NOTIFY catalogChanged)
    Q_PROPERTY(bool refreshing READ isRefreshing NOTIFY catalogChanged)
    Q_PROPERTY(QString searchText READ searchText WRITE setSearchText NOTIFY catalogChanged)
    /// Only the extensions of this repository, by its address; "own" for those
    /// the user wrote, empty for all.
    Q_PROPERTY(QString repositoryFilter READ repositoryFilter WRITE setRepositoryFilter NOTIFY catalogChanged)

    // Looking around
    /// A list of {value, text}.
    Q_PROPERTY(QVariantList sources READ sources NOTIFY catalogChanged)
    Q_PROPERTY(QString sourceId READ sourceId NOTIFY sourceChanged)
    Q_PROPERTY(QString sourceName READ sourceName NOTIFY sourceChanged)
    Q_PROPERTY(bool hasLatest READ hasLatest NOTIFY sourceChanged)
    Q_PROPERTY(Listing listing READ listing NOTIFY resultsChanged)
    Q_PROPERTY(QString query READ query NOTIFY resultsChanged)
    Q_PROPERTY(QAbstractItemModel *results READ results CONSTANT)
    Q_PROPERTY(bool loading READ isLoading NOTIFY resultsChanged)
    Q_PROPERTY(QString resultsError READ resultsError NOTIFY resultsChanged)

    /// Null or {title, cover, description, genres, status, author, loading, error}.
    Q_PROPERTY(QVariant item READ item NOTIFY itemChanged)
    /// A list of {title, details}.
    Q_PROPERTY(QVariantList episodes READ episodes NOTIFY itemChanged)

    Q_PROPERTY(int episode READ episode NOTIFY streamsChanged)
    Q_PROPERTY(bool streamsLoading READ areStreamsLoading NOTIFY streamsChanged)
    Q_PROPERTY(QString streamsError READ streamsError NOTIFY streamsChanged)
    /// A list of {title, details}, best first.
    Q_PROPERTY(QVariantList streams READ streams NOTIFY streamsChanged)

    // Kept across plugins
    /// Series whose episodes were played, newest first: a list of {source,
    /// sourceName, link, title, cover, episode, watched, available}. The
    /// episode is the one played last, empty for a film; watched says whether
    /// it was seen to the end. A film seen to the end leaves the list.
    /// available is false when its plugin is not installed any more.
    Q_PROPERTY(QVariantList watching READ watching NOTIFY savedChanged)
    /// A list of {source, sourceName, link, title, cover, available}, newest first.
    Q_PROPERTY(QVariantList favorites READ favorites NOTIFY savedChanged)
    /// Whether the open title is one of the favorites.
    Q_PROPERTY(bool favorite READ isFavorite NOTIFY savedChanged)
    /// The built-in plugins Continue Watching and Favorites. Switched off,
    /// their lists are empty and nothing is added, but what they kept stays
    /// for when they are switched on again.
    Q_PROPERTY(bool continueWatchingOn READ isContinueWatchingOn WRITE setContinueWatchingOn NOTIFY savedChanged)
    Q_PROPERTY(bool favoritesOn READ isFavoritesOn WRITE setFavoritesOn NOTIFY savedChanged)

    /// A list of {key, kind, title, summary, choices, value}. The kind is
    /// "choice", "choices", "switch" or "text".
    Q_PROPERTY(QVariantList options READ options NOTIFY optionsChanged)

    // Writing
    Q_PROPERTY(DraftState draftState READ draftState NOTIFY draftChanged)
    /// What testing the draft showed.
    Q_PROPERTY(QString draftResult READ draftResult NOTIFY draftChanged)

public:
    enum DraftState { DraftOpen, DraftTesting, DraftWorks, DraftFails };
    Q_ENUM(DraftState)
    enum Listing { Popular, Latest, Search };
    Q_ENUM(Listing)

    /// Both must outlive the controller.
    ExtensionController(IExtensionHost &host, ISettingsStore &settings, QObject *parent = nullptr);

    QVariantList repositories() const;
    QVariantList extensions() const;
    int installedCount() const { return int(m_installed.size()); }
    bool isRefreshing() const { return m_fetching > 0; }
    QString searchText() const { return m_searchText; }
    void setSearchText(const QString &text);
    QString repositoryFilter() const { return m_repositoryFilter; }
    /// A short name, such as "owner/project" for one on GitHub.
    static QString repositoryTitle(const QUrl &address);
    void setRepositoryFilter(const QString &address);
    bool isContinueWatchingOn() const { return m_continueWatchingOn; }
    void setContinueWatchingOn(bool on);
    bool isFavoritesOn() const { return m_favoritesOn; }
    void setFavoritesOn(bool on);

    QVariantList sources() const;
    QString sourceId() const { return m_source.id; }
    QString sourceName() const { return m_source.name; }
    bool hasLatest() const { return m_hasLatest; }
    Listing listing() const { return m_listing; }
    QString query() const { return m_query; }
    QAbstractItemModel *results() { return &m_results; }
    bool isLoading() const { return m_loading; }
    QString resultsError() const { return m_resultsError; }
    QVariant item() const { return m_item ? QVariant(*m_item) : QVariant(); }
    QVariantList episodes() const;
    int episode() const { return m_episode; }
    bool areStreamsLoading() const { return m_streamsLoading; }
    QString streamsError() const { return m_streamsError; }
    QVariantList streams() const;
    QVariantList options() const { return m_options; }
    QVariantList watching() const;
    QVariantList favorites() const;
    bool isFavorite() const;
    DraftState draftState() const { return m_draftState; }
    QString draftResult() const { return m_draftResult; }

    /// Also takes the "Add to Mangayomi" links of websites, and files on this
    /// computer. Returns false if the text is neither.
    Q_INVOKABLE bool addRepository(const QString &text);
    /// Installed extensions stay.
    Q_INVOKABLE void removeRepository(const QString &address);
    Q_INVOKABLE void refresh();
    /// Reads the repositories if that did not happen yet.
    Q_INVOKABLE void ensureCatalog();
    /// Also updates.
    Q_INVOKABLE void install(const QString &id);
    Q_INVOKABLE void remove(const QString &id);

    /// What the user can write: {id, name, language, website, script}. Without
    /// an ID it is a new one, with the first example to start from.
    Q_INVOKABLE QVariantMap draft(const QString &id) const;
    /// What new plugins can start from: {name, description, website, script}.
    Q_INVOKABLE static QVariantList examples();
    /// Saves it, also if it does not work yet, then asks it for its titles.
    /// Returns its ID, or nothing if it was not saved.
    Q_INVOKABLE QString saveDraft(const QVariantMap &draft);
    Q_INVOKABLE void closeDraft();

    Q_INVOKABLE void openSource(const QString &id);
    Q_INVOKABLE void show(tempest::ExtensionController::Listing listing, const QString &query = {});
    Q_INVOKABLE void loadMore();
    Q_INVOKABLE void openItem(int row);
    Q_INVOKABLE void closeItem();
    /// Looks for the streams of an episode.
    Q_INVOKABLE void openEpisode(int row);
    Q_INVOKABLE void play(int stream);
    /// The user chose subtitles, by their label; empty for none. Shown first
    /// next time, if a stream of an extension has them.
    void rememberSubtitle(const QString &label);

    /// Opens a title of the favorites or of the series being watched. For a
    /// series being watched, the episode after the one seen last is chosen, or
    /// the one stopped in.
    Q_INVOKABLE void openSaved(const QString &source, const QString &link);
    /// Adds the open title to the favorites, or removes it.
    Q_INVOKABLE void toggleFavorite();
    Q_INVOKABLE void removeFavorite(const QString &source, const QString &link);
    /// Takes a series off the list of those being watched.
    Q_INVOKABLE void forgetWatching(const QString &source, const QString &link);
    /// The player saw a streamed episode to the end.
    void episodeWatched(const tempest::StreamedEpisode &episode);

    Q_INVOKABLE void loadOptions();
    Q_INVOKABLE void setOption(const QString &key, const QVariant &value);

    /// Nothing if the text names no repository.
    static std::optional<QUrl> repositoryFrom(const QString &text);
    /// Whether a version is newer, such as "1.10" after "1.9".
    static bool isNewer(const QString &version, const QString &than);

signals:
    void catalogChanged();
    void sourceChanged();
    void resultsChanged();
    void itemChanged();
    void streamsChanged();
    void optionsChanged();
    void savedChanged();
    void draftChanged();
    void notice(const QString &text);
    void playRequested(const tempest::StreamRequest &stream);

private:
    struct Repository {
        ExtensionIndex index;
        QString error;
    };
    struct Episode {
        QString title;
        QString details;
        QString link;
    };
    struct Stream {
        StreamRequest request;
        QString label;
    };
    /// A title kept across plugins.
    struct Saved {
        QString source;
        QString sourceName;  ///< As it was then, for when it is removed.
        QString link;
        QString title;
        QString cover;
        QString episode;     ///< Only for series being watched.
        QString episodeLink;
        bool watched = false;
        qint64 at = 0;       ///< When, in milliseconds since 1970.
    };

    void setDraftState(DraftState state, const QString &result = {});
    void fetch(const QString &address);
    void loadPage();
    void clearItem();
    void clearStreams();
    void openLink(const CatalogItem &chosen);
    /// The episode to choose when a series being watched is opened again, or -1.
    int resumeAt(const Saved &entry) const;
    QVariantMap savedRow(const Saved &entry) const;
    static QList<Saved> readSaved(const QJsonValue &list);
    void saveSaved();
    const ExtensionInfo *listed(const QString &id) const;
    int preferredSubtitle(const QList<StreamRequest::Track> &tracks) const;
    static bool isSubtitleText(const QString &text);
    static QString withCueBreaks(QString text);
    QUrl webAddress(const QString &text) const;

    IExtensionHost &m_host;
    ISettingsStore &m_settings;

    QStringList m_addresses;
    QMap<QString, Repository> m_repositories;
    QMap<QString, ExtensionInfo> m_installed;
    QStringList m_installing;
    QString m_searchText;
    QString m_repositoryFilter;
    bool m_continueWatchingOn = true;
    bool m_favoritesOn = true;
    QStringList m_subtitleLabels; ///< Of the stream played last.
    int m_fetching = 0;

    ExtensionInfo m_source;
    bool m_hasLatest = false;
    Listing m_listing = Popular;
    QString m_query;
    CatalogModel m_results;
    int m_page = 0;
    bool m_hasMore = false;
    bool m_loading = false;
    QString m_resultsError;

    std::optional<QVariantMap> m_item;
    QString m_itemLink;
    std::optional<Saved> m_resume; ///< For the title being opened.
    QList<Saved> m_watching;
    QList<Saved> m_favorites;
    QString m_playingSource; ///< Of the stream played last.
    QString m_playingLink;
    QString m_playingEpisode;
    QList<Episode> m_episodes;
    int m_episode = -1;
    QList<Stream> m_streams;
    bool m_streamsLoading = false;
    QString m_streamsError;
    QVariantList m_options;

    DraftState m_draftState = DraftOpen;
    QString m_draftResult;

    // Answers to questions that nobody asks any more are ignored.
    int m_sourceRequest = 0;
    int m_resultsRequest = 0;
    int m_itemRequest = 0;
    int m_streamsRequest = 0;
    int m_draftRequest = 0;
};

} // namespace tempest
