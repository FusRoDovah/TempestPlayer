#pragma once

#include "AniList.h"
#include "Related/IRelatedFinder.h"

#include <QHash>
#include <QObject>

namespace tempest {

class AniListClient;

/// Asks AniList what belongs to an anime. Sends its title or its number there.
class OnlineRelated : public QObject, public IRelatedFinder {
    Q_OBJECT

public:
    /// The folder is where answers about titles are kept; it can be empty. The
    /// client must outlive the object.
    OnlineRelated(AniListClient &client, QString folder, QObject *parent = nullptr);

    void find(const Query &query, Done done) override;
    void cancel() override;

private:
    void ask(int id);
    void finish(const std::optional<Related> &related);

    AniListClient &m_client;
    AniList m_anime;
    int m_question = 0; ///< That is running.
    Done m_done;
    QHash<int, Related> m_known; ///< Since the app was started.
};

} // namespace tempest
