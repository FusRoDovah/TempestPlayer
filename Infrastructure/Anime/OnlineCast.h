#pragma once

#include "AniList.h"
#include "Cast/ICastFinder.h"

#include <QHash>
#include <QJsonDocument>
#include <QObject>
#include <QUrl>

namespace tempest {

class AniListClient;

/// Asks AniList about anime, TVmaze about other series, and Cinemeta, which
/// only knows a few names, about other films. Sends the title or the IMDb ID.
class OnlineCast : public QObject, public ICastFinder {
    Q_OBJECT

public:
    struct Options {
        QString tvmaze = QStringLiteral("https://api.tvmaze.com");
        QString cinemeta = QStringLiteral("https://v3-cinemeta.strem.io");
        QString folder = {}; ///< Where AniList's answers about titles are kept; can be empty.
    };
    /// The client must outlive the object.
    OnlineCast(AniListClient &client, Options options, QObject *parent = nullptr);

    /// The one of AniList's answers to the title that is meant.
    static std::optional<AnimeEntry> entryOf(const Query &query, const QList<AnimeEntry> &entries);

    void find(const Query &query, Done done) override;
    void cancel() override;

private:
    using Next = std::function<void()>;
    using Answer = std::function<void(const QJsonDocument &json)>;

    /// Each hands over to the next place to look if it finds nobody.
    void askAniList(Next next);
    void askTvMaze(Next next);
    void askTvMazeCast(const QJsonObject &show, Next next);
    void askCinemeta(Next next);
    void askCinemetaFilm(const QString &imdb, Next next);

    /// Answers with an empty document if there is nothing.
    void load(const QString &address, Answer answer);
    void finish(const Cast &cast);
    /// Nobody knows the title, or a service could not be reached.
    void giveUp();

    AniListClient &m_client;
    const Options m_options;
    AniList m_anime;
    int m_question = 0; ///< To AniList, that is running.
    int m_search = 0;   ///< Tells late answers from current ones.
    bool m_failed = false;
    Query m_query;
    Done m_done;
    QHash<QString, Cast> m_known; ///< Since the app was started.
};

} // namespace tempest
