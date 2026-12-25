#pragma once

#include "Cast/ICastFinder.h"

#include <QObject>
#include <QVariant>

namespace tempest {

class ExtensionController;
class ISettingsStore;

/// Who plays or voices whom in the title that is open in the catalog. Asks
/// the internet only when the user wants to see it.
class CastController : public QObject {
    Q_OBJECT
    Q_PROPERTY(State state READ state NOTIFY changed)
    /// What was found, such as "Dark (2017)", for noticing a wrong match.
    Q_PROPERTY(QString title READ title NOTIFY changed)
    Q_PROPERTY(QString service READ service NOTIFY changed)
    Q_PROPERTY(QString page READ page NOTIFY changed)
    /// The languages with voices as {value, text}, those with the most first;
    /// empty if the service does not tell them apart.
    Q_PROPERTY(QVariantList languages READ languages NOTIFY changed)
    /// Kept for other titles.
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY changed)
    /// A list of {title, details, picture, actor, actorPicture}. For anime the
    /// title is the character and the actor its voice; otherwise the title is
    /// who plays, and the actor is empty.
    Q_PROPERTY(QVariantList people READ people NOTIFY changed)

public:
    enum State { NotAsked, Loading, Found, NothingFound, Failed };
    Q_ENUM(State)

    /// All must outlive the controller.
    CastController(ICastFinder &finder, ISettingsStore &settings, ExtensionController &extensions, QObject *parent = nullptr);

    State state() const { return m_state; }
    QString title() const;
    QString service() const { return m_cast.service; }
    QString page() const { return m_cast.page; }
    QVariantList languages() const;
    QString language() const;
    void setLanguage(const QString &language);
    QVariantList people() const;

    /// Does nothing if it is known or being looked up.
    Q_INVOKABLE void load();

signals:
    void changed();

private:
    void follow();
    void ask();
    void setState(State state);
    QStringList languageNames() const;

    ICastFinder &m_finder;
    ISettingsStore &m_settings;
    ExtensionController &m_extensions;
    State m_state = NotAsked;
    bool m_isWaiting = false; ///< For the details of the title.
    Cast m_cast;
};

} // namespace tempest
