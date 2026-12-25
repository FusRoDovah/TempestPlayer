#pragma once

#include "Controllers/AnimeController.h"
#include "Controllers/AnimeSyncController.h"
#include "Controllers/AudioController.h"
#include "Controllers/CastController.h"
#include "Controllers/RelatedController.h"
#include "Controllers/ChapterController.h"
#include "Controllers/ExtensionController.h"
#include "Controllers/StremioController.h"
#include "Controllers/HistoryController.h"
#include "Controllers/LibraryController.h"
#include "Controllers/LookController.h"
#include "Controllers/LyricsController.h"
#include "Controllers/PictureController.h"
#include "Controllers/PlaybackController.h"
#include "Controllers/PresenceController.h"
#include "Controllers/PlaylistController.h"
#include "Controllers/ArtistController.h"
#include "Controllers/SeriesController.h"
#include "Controllers/StatsController.h"
#include "Controllers/SubtitleStyleController.h"
#include "Controllers/TagController.h"
#include "Controllers/StreamController.h"
#include "Controllers/TrackController.h"
#include "Controllers/VideoController.h"
#include "Controllers/HomeShareController.h"
#include "Controllers/WatchSyncController.h"

#include <QtQmlIntegration/qqmlintegration.h>
#include <QJSEngine>
#include <QQmlEngine>

// Make the controllers' types known to QML without tying them to QML.

struct AudioControllerQml {
    Q_GADGET
    QML_FOREIGN(tempest::AudioController)
    QML_NAMED_ELEMENT(AudioController)
    QML_UNCREATABLE("Provided by the application")
};

struct TagControllerQml {
    Q_GADGET
    QML_FOREIGN(tempest::TagController)
    QML_NAMED_ELEMENT(TagController)
    QML_UNCREATABLE("Provided by the application")
};

struct SubtitleStyleControllerQml {
    Q_GADGET
    QML_FOREIGN(tempest::SubtitleStyleController)
    QML_NAMED_ELEMENT(SubtitleStyleController)
    QML_UNCREATABLE("Provided by the application")
};

struct TrackControllerQml {
    Q_GADGET
    QML_FOREIGN(tempest::TrackController)
    QML_NAMED_ELEMENT(TrackController)
    QML_UNCREATABLE("Provided by the application")
};

struct SeriesControllerQml {
    Q_GADGET
    QML_FOREIGN(tempest::SeriesController)
    QML_NAMED_ELEMENT(SeriesController)
    QML_UNCREATABLE("Provided by the application")
};

struct HomeShareControllerQml {
    Q_GADGET
    QML_FOREIGN(tempest::HomeShareController)
    QML_NAMED_ELEMENT(HomeShareController)
    QML_UNCREATABLE("Provided by the application")
};

struct WatchSyncControllerQml {
    Q_GADGET
    QML_FOREIGN(tempest::WatchSyncController)
    QML_NAMED_ELEMENT(WatchSyncController)
    QML_UNCREATABLE("Provided by the application")
};

struct VideoControllerQml {
    Q_GADGET
    QML_FOREIGN(tempest::VideoController)
    QML_NAMED_ELEMENT(VideoController)
    QML_UNCREATABLE("Provided by the application")
};

struct ArtistControllerQml {
    Q_GADGET
    QML_FOREIGN(tempest::ArtistController)
    QML_NAMED_ELEMENT(ArtistController)
    QML_UNCREATABLE("Provided by the application")
};

struct StatsControllerQml {
    Q_GADGET
    QML_FOREIGN(tempest::StatsController)
    QML_NAMED_ELEMENT(StatsController)
    QML_UNCREATABLE("Provided by the application")
};

struct StreamControllerQml {
    Q_GADGET
    QML_FOREIGN(tempest::StreamController)
    QML_NAMED_ELEMENT(StreamController)
    QML_UNCREATABLE("Provided by the application")
};

struct ExtensionControllerQml {
    Q_GADGET
    QML_FOREIGN(tempest::ExtensionController)
    QML_NAMED_ELEMENT(ExtensionController)
    QML_UNCREATABLE("Provided by the application")
};

struct CastControllerQml {
    Q_GADGET
    QML_FOREIGN(tempest::CastController)
    QML_NAMED_ELEMENT(CastController)
    QML_UNCREATABLE("Provided by the application")
};

struct RelatedControllerQml {
    Q_GADGET
    QML_FOREIGN(tempest::RelatedController)
    QML_NAMED_ELEMENT(RelatedController)
    QML_UNCREATABLE("Provided by the application")
};

struct StremioControllerQml {
    Q_GADGET
    QML_FOREIGN(tempest::StremioController)
    QML_NAMED_ELEMENT(StremioController)
    QML_UNCREATABLE("Provided by the application")
};

struct LyricsControllerQml {
    Q_GADGET
    QML_FOREIGN(tempest::LyricsController)
    QML_NAMED_ELEMENT(LyricsController)
    QML_UNCREATABLE("Provided by the application")
};

struct PictureControllerQml {
    Q_GADGET
    QML_FOREIGN(tempest::PictureController)
    QML_NAMED_ELEMENT(PictureController)
    QML_UNCREATABLE("Provided by the application")
};

struct ChapterControllerQml {
    Q_GADGET
    QML_FOREIGN(tempest::ChapterController)
    QML_NAMED_ELEMENT(ChapterController)
    QML_UNCREATABLE("Provided by the application")
};

struct PresenceControllerQml {
    Q_GADGET
    QML_FOREIGN(tempest::PresenceController)
    QML_NAMED_ELEMENT(PresenceController)
    QML_UNCREATABLE("Provided by the application")
};

struct PlaybackControllerQml {
    Q_GADGET
    QML_FOREIGN(tempest::PlaybackController)
    QML_NAMED_ELEMENT(PlaybackController)
    QML_UNCREATABLE("Provided by the application")
};

struct PlayQueueQml {
    Q_GADGET
    QML_FOREIGN(tempest::PlayQueue)
    QML_ANONYMOUS
};

struct LibraryControllerQml {
    Q_GADGET
    QML_FOREIGN(tempest::LibraryController)
    QML_NAMED_ELEMENT(LibraryController)
    QML_UNCREATABLE("Provided by the application")
};

struct PlaylistControllerQml {
    Q_GADGET
    QML_FOREIGN(tempest::PlaylistController)
    QML_NAMED_ELEMENT(PlaylistController)
    QML_UNCREATABLE("Provided by the application")
};

struct AnimeControllerQml {
    Q_GADGET
    QML_FOREIGN(tempest::AnimeController)
    QML_NAMED_ELEMENT(AnimeController)
    QML_UNCREATABLE("Provided by the application")
};

struct AnimeSyncControllerQml {
    Q_GADGET
    QML_FOREIGN(tempest::AnimeSyncController)
    QML_NAMED_ELEMENT(AnimeSyncController)
    QML_UNCREATABLE("Provided by the application")
};

struct HistoryControllerQml {
    Q_GADGET
    QML_FOREIGN(tempest::HistoryController)
    QML_NAMED_ELEMENT(HistoryController)
    QML_UNCREATABLE("Provided by the application")
};

/// The look (own design or Tempest theme) for every page, as the singleton TempestLook.
struct LookControllerQml {
    Q_GADGET
    QML_FOREIGN(tempest::LookController)
    QML_NAMED_ELEMENT(TempestLook)
    QML_SINGLETON

public:
    /// Set by the application before the first page is loaded.
    inline static tempest::LookController *instance = nullptr;

    static tempest::LookController *create(QQmlEngine *, QJSEngine *)
    {
        Q_ASSERT(instance);
        QJSEngine::setObjectOwnership(instance, QJSEngine::CppOwnership);
        return instance;
    }
};
