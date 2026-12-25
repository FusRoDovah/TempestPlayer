#pragma once

#include "Watch/IWatchTracker.h"

#include <QFileSystemWatcher>

namespace tempest {

/// TempestTrack, through the folder "TempestPlayer" in its data folder:
/// notes/*.json for what was watched here, library.json for the videos here,
/// and watched.json, which TempestTrack writes, for what it counts as watched.
class TempestWatchFolder final : public IWatchTracker {
    Q_OBJECT

public:
    /// The data folder of TempestTrack, which need not exist.
    explicit TempestWatchFolder(const QString &dataFolder, QObject *parent = nullptr);

    bool isInstalled() const override;
    void setConnected(bool connected) override;
    void send(const QList<WatchedVideo> &videos, const std::optional<QDateTime> &at) override;
    WatchLinkState state() const override;
    void setState(const WatchLinkState &state) override;
    QStringList watched() const override;

private:
    void look();

    QString m_data;
    QString m_folder;
    QFileSystemWatcher m_watcher;
    QDateTime m_seen; ///< When watched.json was changed last.
};

} // namespace tempest
