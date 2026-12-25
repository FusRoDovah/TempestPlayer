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
    /// What the repositories offer, after the filters below: a list of {id,
    /// name, language, version, website, icon, adult, installed, update, busy,
    /// own}. In the order of the chosen repository, otherwise by name.
    Q_PROPERTY(QVariantList extensions READ extensions NOTIFY catalogChanged)
    /// The installed extensions by name, rows as in extensions, whatever the
    /// filters say.
    Q_PROPERTY(QVariantList installed READ installed NOTIFY catalogChanged)
    Q_PROPERTY(int installedCount READ installedCount NOTIFY catalogChanged)
    /// How many extensions of the chosen repository (or of all) the adult and
    /// language filters hide.
    Q_PROPERTY(int hiddenCount READ hiddenCount NOTIFY catalogChanged)
    /// Whether extensions marked as adult are offered and in the catalog. Kept.
    Q_PROPERTY(bool showAdult READ showAdult WRITE setShowAdult NOTIFY catalogChanged)
    /// Only extensions in these languages are offered, by code such as "en";
    /// empty for all. Those for all languages always are. Kept.
    Q_PROPERTY(QStringList languages READ languages WRITE setLanguages NOTIFY catalogChanged)
    /// The languages to choose from, as {value, text}: those the repositories
    /// offer and those chosen.
    Q_PROPERTY(QVariantList availableLanguages READ availableLanguages NOTIFY catalogChanged)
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

    /// Null or {title, cover, description, genres, status, author, imdb, isFilm,
    /// mayBeAnime, loading, error}. The IMDb ID is empty if it is not known;
    /// mayBeAnime is false only for what surely is no anime.
    Q_PROPERTY(QVariant item READ item NOTIFY itemChanged)
    /// A list of {title, details}.
    Q_PROPERTY(QVariantList episodes READ episodes NOTIFY itemChanged)
    /// The seasons to choose from as {text, value}; empty if there is only one.
    Q_PROPERTY(QVariantList seasons READ seasons NOTIFY shownChanged)
    /// The one shown; 0 for specials and episodes without a season.
    Q_PROPERTY(int season READ season WRITE setSeason NOTIFY shownChanged)
    /// Those of the season in the order chosen, with their "row" in "episodes",
    /// which always has all of them, the oldest first.
    Q_PROPERTY(QVariantList shownEpisodes READ shownEpisodes NOTIFY shownChanged)
    Q_PROPERTY(bool newestFirst READ isNewestFirst WRITE setNewestFirst NOTIFY shownChanged)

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
    /// The built-in plugin for Mangayomi extensions. Switched off, the catalog
    /// has no sources, but repositories and installed extensions stay.
    Q_PROPERTY(bool mangayomiOn READ isMangayomiOn WRITE setMangayomiOn NOTIFY catalogChanged)
    /// The built-in plugin for Stremio addons. Switched off, the catalog has
    /// none of them, but the addons stay.
    Q_PROPERTY(bool stremioOn READ isStremioOn WRITE setStremioOn NOTIFY catalogChanged)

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

    /// All must outlive the controller. The host runs Mangayomi extensions,
    /// the addons Stremio addons, whose IDs start with kStremioPrefix.
    ExtensionController(IExtensionHost &host, ISettingsStore &settings, IExtensionHost *addons = nullptr, QObject *parent = nullptr);

    QVariantList repositories() const;
    QVariantList extensions() const;
    QVariantList installed() const;
    int installedCount() const { return int(m_installed.size()); }
    int hiddenCount() const;
    bool showAdult() const { return m_showAdult; }
    void setShowAdult(bool show);
    QStringList languages() const { return m_languages; }
    void setLanguages(const QStringList &languages);
    QVariantList availableLanguages() const;
    /// Such as "English" for "en"; the code itself if it is unknown.
    static QString languageName(const QString &code);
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
    bool isMangayomiOn() const { return m_mangayomiOn; }
    void setMangayomiOn(bool on);
    bool isStremioOn() const { return m_stremioOn; }
    void setStremioOn(bool on);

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
    QVariantList seasons() const;
    int season() const { return m_season; }
    void setSeason(int season);
    QVariantList shownEpisodes() const;
    bool isNewestFirst() const;
    void setNewestFirst(bool on);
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
    /// The title of the episode after (1) or before (-1) the one played last,
    /// whatever is open now. Empty if there is none.
    QString neighbourTitle(int step) const;
    /// Looks for the streams of that episode, or with 0 of the same one, and
    /// plays the one most like the last.
    void playNeighbour(int step);
    /// The player shows this now. Another episode is no longer wanted if it is
    /// something else than the one played last.
    void setCurrent(const QUrl &source);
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

    /// Stremio addons were added, updated or removed.
    void addonsChanged();

    /// The settings of an installed extension; without an ID, of the open one.
    Q_INVOKABLE void loadOptions(const QString &id = {});
    /// Of the extension whose settings were loaded last.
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
    void shownChanged();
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
        qint64 date = 0; ///< In milliseconds; 0 if not known.
        int season = 0;  ///< 0 if not stated.
    };
    struct Stream {
        StreamRequest request;
        QString label;
    };
    /// What was played last. The user can look at other titles meanwhile.
    struct Playing {
        ExtensionInfo source;
        QString link;
        QString title;
        QString cover;
        QList<Episode> episodes;
        int episode = -1;
        Stream stream;
        bool mayBeAnime = true;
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
    /// Where the user is, else the first season.
    int seasonToShow() const;
    void clearStreams();
    void openLink(const CatalogItem &chosen);
    static QString streamTitle(const QString &series, const QList<Episode> &episodes, int episode);
    /// Those that can be played. hasOther says whether there were others.
    QList<Stream> readStreams(const QJsonValue &list, const QString &title, bool &hasOther) const;
    static QString noStreamsText(bool hasOther);
    void start(const Playing &playing);
    /// Websites list either end first.
    static bool isListedNewestFirst(const QList<Episode> &episodes);
    /// The next (1) or previous (-1) episode, or -1.
    static int neighbourOf(const QList<Episode> &episodes, int at, int step);
    /// The stream most like this one: the same release group, quality and host.
    static int mostLike(const Stream &last, const QList<Stream> &streams);
    /// The episode to choose when a series being watched is opened again, or -1.
    int resumeAt(const Saved &entry) const;
    QVariantMap savedRow(const Saved &entry) const;
    static QList<Saved> readSaved(const QJsonValue &list);
    void saveSaved();
    const ExtensionInfo *listed(const QString &id) const;
    /// The one that runs this extension or addon.
    IExtensionHost &hostOf(const QString &id) const;
    /// An installed extension or addon, if there is one by this ID.
    std::optional<ExtensionInfo> sourceFor(const QString &id) const;
    /// Whether the adult and language filters let it through.
    bool passesFilters(const ExtensionInfo &extension) const;
    QVariantMap extensionRow(const ExtensionInfo &extension) const;
    int preferredSubtitle(const QList<StreamRequest::Track> &tracks) const;
    static bool isSubtitleText(const QString &text);
    static QString withCueBreaks(QString text);
    QUrl webAddress(const QString &text) const;

    IExtensionHost &m_host;
    IExtensionHost *m_addons;
    ISettingsStore &m_settings;

    QStringList m_addresses;
    QMap<QString, Repository> m_repositories;
    QMap<QString, ExtensionInfo> m_installed;
    QStringList m_installing;
    QString m_searchText;
    QString m_repositoryFilter;
    bool m_showAdult = false;
    QStringList m_languages;
    bool m_continueWatchingOn = true;
    bool m_favoritesOn = true;
    bool m_mangayomiOn = true;
    bool m_stremioOn = true;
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
    Playing m_playing;
    QString m_playingEpisode; ///< Its link, until it was seen to the end.
    QList<Episode> m_episodes;
    int m_episode = -1;
    int m_season = 0;
    QList<Stream> m_streams;
    bool m_streamsLoading = false;
    QString m_streamsError;
    QVariantList m_options;
    QString m_optionsId; ///< Whose settings m_options are.

    DraftState m_draftState = DraftOpen;
    QString m_draftResult;

    // Answers to questions that nobody asks any more are ignored.
    int m_sourceRequest = 0;
    int m_resultsRequest = 0;
    int m_itemRequest = 0;
    int m_streamsRequest = 0;
    int m_neighbourRequest = 0;
    int m_draftRequest = 0;
    int m_optionsRequest = 0;
};

} // namespace tempest
