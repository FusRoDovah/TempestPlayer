#pragma once

#include "Settings/ISettingsStore.h"
#include "Themes/IThemeSource.h"

#include <QObject>
#include <QVariantList>
#include <QVariantMap>

namespace tempest {

/// The look of the player: its own design, or the Tempest theme that every Tempest app shares.
/// Only colours, fonts, roundness and border width change; the layout stays the same.
class LookController : public QObject {
    Q_OBJECT
    /// Use the Tempest theme instead of the player's own look.
    Q_PROPERTY(bool tempest READ isTempest WRITE setTempest NOTIFY changed)
    /// The player's colour names (background, accent, text, ...) as "#AARRGGBB".
    Q_PROPERTY(QVariantMap colors READ colors NOTIFY changed)
    Q_PROPERTY(QString headingFamily READ headingFamily NOTIFY changed)
    Q_PROPERTY(QString bodyFamily READ bodyFamily NOTIFY changed)
    Q_PROPERTY(int roundness READ roundness NOTIFY changed)
    Q_PROPERTY(int borderWidth READ borderWidth NOTIFY changed)
    Q_PROPERTY(QString themeName READ themeName NOTIFY changed)
    /// [{id, name}], Default first.
    Q_PROPERTY(QVariantList themes READ themes NOTIFY changed)
    /// The player's own theme, or empty if it follows the global theme.
    Q_PROPERTY(QString own READ own NOTIFY changed)
    Q_PROPERTY(QString globalName READ globalName NOTIFY changed)
    /// TempestHome is set to give every app the same theme, so a choice here waits.
    Q_PROPERTY(bool fixed READ isFixed NOTIFY changed)
    /// Show the theme's background art, when it has one (otherwise the player's ornaments).
    Q_PROPERTY(bool art READ showsArt WRITE setArt NOTIFY changed)
    /// The parts of the theme's background art: [{x, y, width, height, originX, originY, unit, animations}],
    /// in art coordinates (1280 x 900), the still part first. Empty without art.
    Q_PROPERTY(QVariantList motifParts READ motifParts NOTIFY changed)
    Q_PROPERTY(double motifOpacity READ motifOpacity NOTIFY changed)
    /// Changes whenever the art does, for image://motif/<key>/<part>.
    Q_PROPERTY(QString motifKey READ motifKey NOTIFY changed)

public:
    /// Both must outlive the controller.
    LookController(IThemeSource &source, ISettingsStore &settings, QObject *parent = nullptr);

    bool isTempest() const { return m_tempest; }
    void setTempest(bool tempest);
    QVariantMap colors() const { return m_colors; }
    QString headingFamily() const { return m_theme.headingFamily; }
    QString bodyFamily() const { return m_theme.bodyFamily; }
    int roundness() const { return m_theme.roundness; }
    int borderWidth() const { return m_theme.borderWidth; }
    QString themeName() const { return m_theme.name; }
    QVariantList themes() const;
    QString own() const { return m_source.own(); }
    QString globalName() const;
    bool isFixed() const { return m_source.mode() == QStringLiteral("global"); }
    bool showsArt() const { return m_art; }
    void setArt(bool art);
    QVariantList motifParts() const;
    double motifOpacity() const { return m_theme.motifOpacity; }
    QString motifKey() const { return QStringLiteral("%1-%2").arg(m_theme.id).arg(m_generation); }
    /// The parts themselves, for drawing them.
    QList<MotifPart> motif() const { return m_theme.motif; }

    /// A theme for the player, or an empty id to follow the global theme.
    Q_INVOKABLE bool choose(const QString &id);

    /// The theme's colours under the player's names. Public for the tests.
    static QVariantMap playerColors(const TempestTheme &theme);

signals:
    void changed();
    /// New art (motifKey and motif()), sent just before changed(): QML asks for the pictures of the
    /// new key at once, so whatever draws them has to have them before.
    void motifReplaced();

private:
    void reload();

    IThemeSource &m_source;
    ISettingsStore &m_settings;
    bool m_tempest;
    bool m_art;
    int m_generation = 0;
    TempestTheme m_theme;
    QVariantMap m_colors;
};

} // namespace tempest
