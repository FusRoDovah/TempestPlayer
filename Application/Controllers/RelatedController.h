#pragma once

#include "Related/IRelatedFinder.h"

#include <QObject>
#include <QVariant>

namespace tempest {

class ExtensionController;

/// What belongs to an anime: sequels, films, the manga it comes from. Either
/// for the title that is open in the catalog, when the user wants to see it, or
/// for a series of the library.
class RelatedController : public QObject {
    Q_OBJECT
    Q_PROPERTY(State state READ state NOTIFY changed)
    /// What was found, such as "Name (2018)", for noticing a wrong match.
    Q_PROPERTY(QString title READ title NOTIFY changed)
    Q_PROPERTY(QString page READ page NOTIFY changed)
    /// The number given to loadFor(); 0 for the title in the catalog.
    Q_PROPERTY(int id READ id NOTIFY changed)
    /// A list of {id, title, relation, details, picture, page, isAnime}.
    Q_PROPERTY(QVariantList titles READ titles NOTIFY changed)

public:
    enum State { NotAsked, Loading, Found, NothingFound, Failed };
    Q_ENUM(State)

    /// All must outlive the controller. Without extensions, only loadFor() works.
    explicit RelatedController(IRelatedFinder &finder, ExtensionController *extensions = nullptr, QObject *parent = nullptr);

    State state() const { return m_state; }
    QString title() const;
    QString page() const { return m_related.page; }
    int id() const { return m_id; }
    QVariantList titles() const;

    /// For the open title of the catalog. Does nothing if it is known or being
    /// looked up.
    Q_INVOKABLE void load();
    /// For an anime by its number at AniList. Does nothing for the same again.
    Q_INVOKABLE void loadFor(int id);

signals:
    void changed();

private:
    void follow();
    void ask();
    void find(const IRelatedFinder::Query &query);
    void setState(State state);

    IRelatedFinder &m_finder;
    ExtensionController *m_extensions;
    State m_state = NotAsked;
    bool m_isWaiting = false; ///< For the details of the title.
    int m_id = 0;
    Related m_related;
};

} // namespace tempest
