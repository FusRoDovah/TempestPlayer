#pragma once

#include "Anime/IAnimeFinder.h"

#include <QJsonArray>
#include <QObject>

namespace tempest {

class AniListClient;

/// Looks anime up at anilist.co, without an account. Sends the title of a
/// series, nothing else. Keeps answers and covers in a folder.
class AniList : public QObject, public IAnimeFinder {
    Q_OBJECT

public:
    /// Without a folder nothing is kept, and there are no covers. The client
    /// must outlive the object.
    AniList(AniListClient &client, QString folder, QObject *parent = nullptr);

    void find(const Query &query, Done done) override;
    void cancel() override;
    void loadCover(const AnimeEntry &entry, CoverDone done) override;

    static QList<AnimeEntry> entriesOf(const QJsonArray &media);
    /// Without markup, hidden spoilers and the name of the source.
    static QString plainText(const QString &description);

private:
    struct Answer {
        QJsonArray media;
        bool isOld = false;
    };
    QString fileFor(const Query &query) const;
    std::optional<Answer> kept(const Query &query) const;
    void keep(const QJsonArray &media) const;
    void fail();

    AniListClient &m_client;
    const QString m_folder;
    int m_question = 0; ///< That is running.
    Query m_query;
    Done m_done;
};

} // namespace tempest
