#pragma once

#include "Playback/StreamRequest.h"
#include "Settings/ISettingsStore.h"
#include "Watch/IWatchTracker.h"

#include <QObject>
#include <QSet>

namespace tempest {

class VideoController;

/// Keeps the videos watched here and a tracker such as TempestWatch together.
/// Watched episodes and films go there, and what the tracker counts as
/// watched is marked here. Neither side is ever taken back.
class WatchSyncController : public QObject {
    Q_OBJECT
    /// The tracker is installed on this computer.
    Q_PROPERTY(bool available READ isAvailable NOTIFY changed)
    Q_PROPERTY(bool enabled READ isEnabled WRITE setEnabled NOTIFY changed)

public:
    /// All must outlive the controller.
    WatchSyncController(VideoController &videos, ISettingsStore &settings, IWatchTracker &tracker, QObject *parent = nullptr);

    bool isAvailable() const { return m_tracker.isInstalled(); }
    bool isEnabled() const { return m_enabled; }
    void setEnabled(bool enabled);

    /// A file of the library was played to the end.
    void addFinished(const QString &path);
    /// An episode of a stream was played to the end.
    void addStreamed(const tempest::StreamedEpisode &episode);

signals:
    void changed();

private:
    void connectTracker();
    void sync();

    VideoController &m_videos;
    ISettingsStore &m_settings;
    IWatchTracker &m_tracker;
    bool m_enabled;
    bool m_ready = false;  ///< The library was read.
    bool m_first = false;  ///< Nothing was told yet, so nobody knows when it was watched.
    WatchLinkState m_told; ///< As the tracker has it.
};

} // namespace tempest
