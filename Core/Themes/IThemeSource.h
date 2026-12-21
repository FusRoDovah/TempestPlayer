#pragma once

#include <QHash>
#include <QList>
#include <QObject>
#include <QString>

namespace tempest {

/// One Tempest theme: the shared look of all Tempest apps (github.com/FusRoDovah/TempestThemes).
/// Themes are data only: colours, a roundness and two fonts by name.
struct TempestTheme {
    QString id;
    QString name;
    /// As 0xAARRGGBB, by the names of the theme format: primary, surface, onSurface, ...
    QHash<QString, quint32> colors;
    QString headingFamily;         ///< A bundled font; empty if unknown.
    QString bodyFamily;
    int roundness = 8;             ///< Pixels.
};

/// Where the themes come from. The shared folder belongs to no app; TempestHome
/// can manage it, but it is never needed.
class IThemeSource : public QObject {
    Q_OBJECT

public:
    using QObject::QObject;

    /// The theme this app should show now. Always a theme: broken or missing ones fall back to Default.
    virtual TempestTheme current() const = 0;
    /// Every theme there is to choose from, Default first.
    virtual QList<TempestTheme> themes() const = 0;
    /// This app's own choice, or empty if it follows the global theme.
    virtual QString own() const = 0;
    /// "global-with-overrides", "global" (every app the same) or "individual".
    virtual QString mode() const = 0;
    virtual QString globalId() const = 0;
    /// Give this app its own theme, or follow the global theme with an empty id. False if it could not be saved.
    virtual bool choose(const QString &id) = 0;

signals:
    /// Any Tempest app changed the shared settings or themes.
    void changed();
};

} // namespace tempest
