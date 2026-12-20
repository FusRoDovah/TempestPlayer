#pragma once

#include "Anime/AnimeMatch.h"
#include "Anime/IAnimeAccount.h"
#include "Playback/StreamRequest.h"
#include "Settings/ISettingsStore.h"

#include <QElapsedTimer>
#include <QJsonObject>
#include <QObject>
#include <QSet>
#include <QTimer>

namespace tempest {

class AnimeController;
class VideoController;

/// Keeps the episodes watched here and the user's list at AniList together.
/// Both only ever grow by themselves: progress is never taken back on either
/// side, because that could be a mistake. Changes made while offline follow
/// later, because only the difference counts.
class AnimeSyncController : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool signedIn READ isSignedIn NOTIFY changed)
    Q_PROPERTY(bool signingIn READ isSigningIn NOTIFY changed)
    Q_PROPERTY(bool busy READ isBusy NOTIFY changed)
    Q_PROPERTY(QString userName READ userName NOTIFY changed)
    /// Set while something does not work.
    Q_PROPERTY(QString problem READ problem NOTIFY changed)
    /// Whether the user has to enter the ID of an application.
    Q_PROPERTY(bool needsClientId READ needsClientId CONSTANT)
    Q_PROPERTY(QString clientId READ clientId WRITE setClientId NOTIFY changed)
    /// The user's list is known, so it can be changed.
    Q_PROPERTY(bool hasList READ hasList NOTIFY changed)
    /// Whether the open season can be on the list.
    Q_PROPERTY(bool canTrack READ canTrack NOTIFY seasonChanged)
    /// Of the open season.
    Q_PROPERTY(Status status READ status WRITE setStatus NOTIFY seasonChanged)
    Q_PROPERTY(int progress READ progress NOTIFY seasonChanged)
    Q_PROPERTY(int episodes READ episodes NOTIFY seasonChanged)

public:
    enum Status { NotListed, Watching, Planned, Paused, Dropped, Completed, Rewatching };
    Q_ENUM(Status)

    /// All must outlive the controller.
    AnimeSyncController(AnimeController &anime, VideoController &videos, ISettingsStore &settings, IAnimeAccount &account,
                        QObject *parent = nullptr);

    bool isSignedIn() const { return m_account.isSignedIn(); }
    bool isSigningIn() const { return m_account.isSigningIn(); }
    bool isBusy() const { return m_isLoading || m_saving > 0; }
    bool hasList() const { return m_list.has_value(); }
    QString userName() const { return m_list ? m_list->userName : QString(); }
    QString problem() const { return m_problem; }
    bool needsClientId() const { return m_account.needsClientId(); }
    QString clientId() const { return m_account.clientId(); }
    void setClientId(const QString &clientId);
    bool canTrack() const { return m_list && !m_parts.isEmpty(); }
    Status status() const;
    void setStatus(Status status);
    int progress() const;
    int episodes() const { return m_episodes; }

    /// Of any anime, by its number at the service. seasonChanged() tells when
    /// these can have changed.
    Q_INVOKABLE tempest::AnimeSyncController::Status statusOf(int id) const;
    Q_INVOKABLE int progressOf(int id) const;
    /// The episodes (0 if not known) are all watched if it is completed.
    Q_INVOKABLE void setStatusOf(int id, tempest::AnimeSyncController::Status status, int episodes);

    /// Counts an episode that is not in the library.
    void addStreamed(const tempest::StreamedEpisode &episode);
    /// The user said what this title of a website is. Used if the title alone
    /// does not tell.
    Q_INVOKABLE void rememberStreamed(const QString &series, int id, int episodes);

    /// Also allows to look up anime, without which there is nothing to sync.
    Q_INVOKABLE void signIn();
    Q_INVOKABLE void cancelSignIn() { m_account.cancelSignIn(); }
    Q_INVOKABLE void signOut();
    Q_INVOKABLE void syncNow();

signals:
    void changed();
    void seasonChanged();
    void notice(const QString &text);

private:
    /// Progress of an anime here and at the service when they last agreed.
    struct Agreed {
        int here = 0;
        int there = 0;
    };
    /// The episodes in the library that belong to one entry of the service.
    struct Local {
        AnimeEntry entry;
        int watched = 0; ///< The last of them, counted as the entry does.
        QList<std::pair<int, QString>> open; ///< Numbers and videos not started.
    };
    /// Streamed episodes on their way to the list.
    struct Streamed {
        QString title;
        int number = 0;
        int episodes = 0;
    };
    void addStreamed(const StreamedEpisode &episode, const QList<AnimeEntry> &entries);
    bool saveStreamed();
    void retryLater();
    static IAnimeAccount::Change progressChange(int watched, int episodes, const IAnimeAccount::Entry *there);
    void resetSession();
    void sync();
    void load();
    void apply();
    void save(int id, const IAnimeAccount::Change &change, int here);
    QHash<int, Local> localEntries() const;
    Agreed agreed(int id) const;
    void agree(int id, Agreed agreed);
    void updateSeason();
    /// The part of the open season that the user is at.
    const AnimeEntry *currentPart() const;

    AnimeController &m_anime;
    VideoController &m_videos;
    ISettingsStore &m_settings;
    IAnimeAccount &m_account;
    std::optional<IAnimeAccount::List> m_list;
    QElapsedTimer m_listAge;
    QElapsedTimer m_lastFailure;
    QHash<int, Streamed> m_streamed; ///< By the number of the anime.
    QJsonObject m_agreed; ///< By the number of the anime: [here, there].
    bool m_isLoading = false;
    int m_saving = 0; ///< Changes on their way.
    QString m_problem;
    QTimer m_sync;
    int m_session = 0; ///< Tells late answers from current ones.
    QList<AnimeEntry> m_parts; ///< Of the open season.
    int m_episodes = 0;
};

} // namespace tempest
