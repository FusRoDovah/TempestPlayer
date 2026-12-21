#pragma once

#include "Settings/ISettingsStore.h"
#include "Themes/IThemeSource.h"

#include <QObject>
#include <QVariantList>
#include <QVariantMap>

namespace tempest {

/// The look of the player: its own design, or the Tempest theme that every Tempest app shares.
/// Only colours, fonts and roundness change; the layout stays the same.
class LookController : public QObject {
    Q_OBJECT
    /// Use the Tempest theme instead of the player's own look.
    Q_PROPERTY(bool tempest READ isTempest WRITE setTempest NOTIFY changed)
    /// The player's colour names (background, accent, text, ...) as "#AARRGGBB".
    Q_PROPERTY(QVariantMap colors READ colors NOTIFY changed)
    Q_PROPERTY(QString headingFamily READ headingFamily NOTIFY changed)
    Q_PROPERTY(QString bodyFamily READ bodyFamily NOTIFY changed)
    Q_PROPERTY(int roundness READ roundness NOTIFY changed)
    Q_PROPERTY(QString themeName READ themeName NOTIFY changed)
    /// [{id, name}], Default first.
    Q_PROPERTY(QVariantList themes READ themes NOTIFY changed)
    /// The player's own theme, or empty if it follows the global theme.
    Q_PROPERTY(QString own READ own NOTIFY changed)
    Q_PROPERTY(QString globalName READ globalName NOTIFY changed)
    /// TempestHome is set to give every app the same theme, so a choice here waits.
    Q_PROPERTY(bool fixed READ isFixed NOTIFY changed)

public:
    /// Both must outlive the controller.
    LookController(IThemeSource &source, ISettingsStore &settings, QObject *parent = nullptr);

    bool isTempest() const { return m_tempest; }
    void setTempest(bool tempest);
    QVariantMap colors() const { return m_colors; }
    QString headingFamily() const { return m_theme.headingFamily; }
    QString bodyFamily() const { return m_theme.bodyFamily; }
    int roundness() const { return m_theme.roundness; }
    QString themeName() const { return m_theme.name; }
    QVariantList themes() const;
    QString own() const { return m_source.own(); }
    QString globalName() const;
    bool isFixed() const { return m_source.mode() == QStringLiteral("global"); }

    /// A theme for the player, or an empty id to follow the global theme.
    Q_INVOKABLE bool choose(const QString &id);

    /// The theme's colours under the player's names. Public for the tests.
    static QVariantMap playerColors(const TempestTheme &theme);

signals:
    void changed();

private:
    void reload();

    IThemeSource &m_source;
    ISettingsStore &m_settings;
    bool m_tempest;
    TempestTheme m_theme;
    QVariantMap m_colors;
};

} // namespace tempest
