#pragma once

#include "Presence/ICoverFinder.h"

#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QUrl>

class QNetworkAccessManager;
class QNetworkReply;
class QNetworkRequest;

namespace tempest {

/// Looks a song's album up at MusicBrainz, and its picture at the Cover Art
/// Archive. Sends the names of the artist, album and song, nothing else.
class CoverArtArchive : public QObject, public ICoverFinder {
    Q_OBJECT

public:
    struct Endpoints {
        QUrl search{QStringLiteral("https://musicbrainz.org/ws/2/release")};
        QString pictures{QStringLiteral("https://coverartarchive.org/")};
    };

    explicit CoverArtArchive(QObject *parent = nullptr);
    CoverArtArchive(Endpoints endpoints, int msBetweenSearches, QObject *parent = nullptr);

    void find(const Song &song, Done done) override;

private:
    struct Query {
        QString release;
        QString artist;
    };
    void search(int id);
    void tryPicture(int id);
    void answer(int id, const std::optional<QString> &address);
    QNetworkRequest request(const QUrl &url) const;

    const Endpoints m_endpoints;
    const int m_msBetween; ///< MusicBrainz allows one request per second.
    QNetworkAccessManager *m_network;
    QElapsedTimer m_sinceSearch;
    int m_id = 0;
    int m_retries = 0;
    QList<Query> m_queries;
    QStringList m_groups; ///< Albums that may have a picture.
    Done m_done;
};

} // namespace tempest
