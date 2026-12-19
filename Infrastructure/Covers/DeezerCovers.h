#pragma once

#include "Presence/ICoverFinder.h"

#include <QList>
#include <QObject>
#include <QUrl>

class QNetworkAccessManager;

namespace tempest {

/// Looks a song up at Deezer, whose public search needs no account and knows
/// far more releases than MusicBrainz. Sends the first artist and the title.
class DeezerCovers : public QObject, public ICoverFinder {
    Q_OBJECT

public:
    struct Match {
        QString artist;
        QString title;
        QString album;
        QString picture;
    };

    /// Asks the next finder if Deezer does not know the song or cannot be
    /// reached. It must outlive this object.
    explicit DeezerCovers(ICoverFinder &next, QObject *parent = nullptr);
    DeezerCovers(ICoverFinder &next, QUrl search, QObject *parent = nullptr);

    void find(const Song &song, Done done) override;

    /// The picture of the match that is the song, preferably from its album.
    static QString pictureFor(const Song &song, const QList<Match> &matches);

private:
    ICoverFinder &m_next;
    const QUrl m_search;
    QNetworkAccessManager *m_network;
    int m_id = 0;
};

} // namespace tempest
