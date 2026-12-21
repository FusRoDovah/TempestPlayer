#pragma once

#include "Library/UserTypes.h"
#include "Settings/ISettingsStore.h"

#include <QDateTime>
#include <QJsonObject>
#include <QObject>

namespace tempest {

class StoreRunner;

/// What TempestPlayer shares with TempestHome: what was played last, and how far.
///
/// TempestHome never opens Player's database. Instead Player keeps a small file in the
/// shared Tempest folder up to date, which Home only reads (the activity contract of TempestHome):
///
///     %APPDATA%\Tempest\activity\tempestplayer.json
///     {"activityFile": 1, "app": "tempestplayer", "updatedAt": "…Z",
///      "items": [{"kind": "track", "title": "…", "subtitle": "Artist", "progress": 0.5,
///                 "at": "…Z", "path": "C:\\Music\\…"}]}
///
/// The file stays on this computer. Switching sharing off removes it, and clearing the history
/// empties it. Player works the same without TempestHome.
class HomeShareController : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool enabled READ isEnabled WRITE setEnabled NOTIFY changed)

public:
    /// folder: the shared Tempest folder. Runner and settings must outlive the controller.
    HomeShareController(StoreRunner &runner, ISettingsStore &settings, const QString &folder, QObject *parent = nullptr);

    bool isEnabled() const { return m_enabled; }
    void setEnabled(bool enabled);

    QString file() const;
    /// Reads the latest history and writes the file, or removes it when sharing is off.
    void update();

    /// The content of the file for these history items, newest first.
    static QJsonObject activity(const QList<HistoryItem> &items, const QDateTime &now);

signals:
    void changed();

private:
    void write(const QList<HistoryItem> &items);

    StoreRunner &m_runner;
    ISettingsStore &m_settings;
    QString m_folder;
    bool m_enabled;
    QByteArray m_last; ///< The items last written, to leave an unchanged file alone.
};

} // namespace tempest
