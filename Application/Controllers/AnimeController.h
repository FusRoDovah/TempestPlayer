#pragma once

#include "Anime/IAnimeFinder.h"
#include "Models/AnimeList.h"
#include "Playback/StreamRequest.h"
#include "Settings/ISettingsStore.h"

#include <QDeadlineTimer>
#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QSet>
#include <QTimer>
#include <QVariantMap>

namespace tempest {

class VideoController;
struct SeriesItem;

/// Finds out which series of the video library are anime, and what they are
/// about. Asks the internet only if the user wants that.
class AnimeController : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool online READ isOnline WRITE setOnline NOTIFY onlineChanged)
    /// The series that are anime.
    Q_PROPERTY(QAbstractItemModel *list READ list CONSTANT)
    /// How many series are still to be looked up.
    Q_PROPERTY(int waiting READ waiting NOTIFY stateChanged)
    /// The service could not be reached.
    Q_PROPERTY(bool failed READ hasFailed NOTIFY stateChanged)
    /// About the season that is open: "id", "title", "description", "cover",
    /// "format", "year", "studio", "score", "genres", "episodes" (0 if not
    /// known), "ofSeason" and "address". Empty if it is no known anime.
    Q_PROPERTY(QVariantMap details READ details NOTIFY detailsChanged)
    /// What the user searched: objects with "id", "title", "otherTitle",
    /// "format", "year" and "episodes".
    Q_PROPERTY(QVariantList results READ results NOTIFY resultsChanged)
    Q_PROPERTY(SearchState searchState READ searchState NOTIFY resultsChanged)
    /// The language of the series' titles.
    Q_PROPERTY(Titles titles READ titles WRITE setTitles NOTIFY titlesChanged)
    /// The user decided what the open series is.
    Q_PROPERTY(bool isChosen READ isChosen NOTIFY detailsChanged)

public:
    enum SearchState { NotSearched, Searching, Searched, SearchFailed };
    Q_ENUM(SearchState)
    /// Where a title does not exist, the next best is used.
    enum Titles { FileTitles, EnglishTitles, RomajiTitles, JapaneseTitles };
    Q_ENUM(Titles)

    /// All must outlive the controller.
    AnimeController(VideoController &videos, ISettingsStore &settings, IAnimeFinder &finder, QObject *parent = nullptr);

    bool isOnline() const { return m_online; }
    void setOnline(bool online);
    QAbstractItemModel *list() { return &m_list; }
    int waiting() const;
    bool hasFailed() const { return m_failed; }
    QVariantMap details() const { return m_details; }
    QVariantList results() const { return m_results; }
    SearchState searchState() const { return m_searchState; }
    bool isChosen() const;
    Titles titles() const { return m_titles; }
    void setTitles(Titles titles);

    /// What a season of a series in the library is.
    std::optional<AnimeMatch> match(const SeriesItem &series, int season);
    /// The series of the library with this entry as {series, season}; empty if
    /// there is none.
    Q_INVOKABLE QVariantMap seriesWith(int id);
    /// An episode as the service counts it.
    struct Identified {
        AnimeEntry entry;
        int number = 0;         ///< In this entry, which can be a part of a season.
        int seasonEpisodes = 0; ///< With all parts; 0 if not known.
    };
    /// Finds out what an episode is that is not in the library; nothing if that
    /// is unclear. Not answered until the service can be reached, and not at
    /// all while looking up is switched off.
    void identify(const StreamedEpisode &episode, std::function<void(const std::optional<Identified> &found)> done);
    /// The user said what this title of a website is. Used if the title alone
    /// does not tell.
    Q_INVOKABLE void rememberStreamed(const QString &series, int id, int episodes);
    /// The title in the language that the user wants; empty for that of the files.
    QString titleOf(const AnimeEntry &entry) const;
    /// "Name" for "Name (Dub)".
    Q_INVOKABLE QString plainTitle(const QString &title) const;

    Q_INVOKABLE void retry();
    /// Looks for what the open season could be.
    Q_INVOKABLE void search(const QString &title);
    Q_INVOKABLE void clearSearch();
    /// The open season is this result.
    Q_INVOKABLE void choose(int id);
    /// The open series is no anime.
    Q_INVOKABLE void dismiss();
    /// Takes back what the user decided about the open series.
    Q_INVOKABLE void decideAutomatically();

signals:
    void onlineChanged();
    void stateChanged();
    void detailsChanged();
    void resultsChanged();
    void titlesChanged();

private:
    struct Job {
        enum Kind { Series, Entry, Search, Title };
        Kind kind;
        IAnimeFinder::Query query;
        QString seriesId = {};
        std::function<void(const QList<AnimeEntry> &)> done = {};
    };
    void refresh();
    void work();
    void finish(const Job &job, const std::optional<QList<AnimeEntry>> &entries);
    void update();
    void forget();
    void store();
    QJsonObject choiceFor(const QString &seriesId) const;
    const std::optional<AnimeMatch> &foundFor(const SeriesItem &series, int season);
    std::optional<Identified> identifyFrom(const StreamedEpisode &episode, const QList<AnimeEntry> &entries) const;
    QString titleFor(const SeriesItem &series);
    QUrl coverOf(const AnimeEntry &entry);
    void setResults(const QVariantList &results, SearchState state);

    VideoController &m_videos;
    ISettingsStore &m_settings;
    IAnimeFinder &m_finder;
    bool m_online;
    Titles m_titles;
    /// By series: {"none": true}, or the number of an entry for each season.
    QJsonObject m_choices;
    QHash<QString, QList<AnimeEntry>> m_found; ///< By series.
    /// By series, then by season and last episode. Comparing titles takes time.
    QHash<QString, QHash<std::pair<int, int>, std::optional<AnimeMatch>>> m_matches;
    QHash<int, AnimeEntry> m_entries;          ///< Those that the user chose.
    QHash<int, QUrl> m_covers;                 ///< Empty while one is loaded.
    QList<Job> m_jobs;                         ///< The first is running if m_isBusy.
    bool m_isBusy = false;
    bool m_failed = false;
    QDeadlineTimer m_retryFrom;
    QTimer m_update;
    QVariantMap m_details;
    QVariantList m_results;
    QList<AnimeEntry> m_resultEntries;
    SearchState m_searchState = NotSearched;
    AnimeListModel m_list;
    int m_session = 0; ///< Tells late covers from current ones.
};

} // namespace tempest
