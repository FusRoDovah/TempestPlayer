#pragma once

#include "Themes/IThemeSource.h"

#include <QFileSystemWatcher>
#include <QHash>
#include <QJsonObject>
#include <QTimer>

#include <optional>

namespace tempest {

/// The Tempest themes in the folder that all Tempest apps share (%APPDATA%\Tempest).
/// Works like the tempest-themes package of the other apps: the folder belongs to no app,
/// the first one that needs it creates it, built-in themes are refreshed to newer versions,
/// themes of the user are never touched, and a broken folder falls back to the built-in themes.
class SharedThemeFolder final : public IThemeSource {
    Q_OBJECT

public:
    /// bundled: a folder with themes/<id>/theme.json and fonts/fonts.json (":/tempest" in the app).
    SharedThemeFolder(const QString &appId, const QString &root, const QString &bundled, QObject *parent = nullptr);

    /// TEMPEST_DIR, or %APPDATA%\Tempest.
    static QString defaultRoot();

    /// Makes the bundled fonts known to the application. Needs a QGuiApplication.
    void loadFonts();

    TempestTheme current() const override;
    QList<TempestTheme> themes() const override;
    QString own() const override;
    QString mode() const override;
    QString globalId() const override;
    bool choose(const QString &id) override;

    /// Starts telling about changes made by any Tempest app.
    void watch();

private:
    QJsonObject config() const;
    std::optional<TempestTheme> load(const QString &folder, const QString &id) const;
    void addMotif(TempestTheme &theme, const QString &folder) const;
    bool ensure();
    bool locked(const std::function<bool()> &work);
    bool writeConfig(QJsonObject config);
    void rewatch();

    QString m_app;
    QString m_root;
    QString m_bundled;
    QHash<QString, QString> m_families; ///< Font id to family.
    QHash<QString, quint32> m_defaults; ///< Colours of the Default theme, for anything missing.
    QFileSystemWatcher m_watcher;
    QTimer m_settle;
};

} // namespace tempest
