tempest_add_layer(tempest_application
    Controllers/HistoryController.cpp
    Controllers/HistoryController.h
    Controllers/LibraryController.cpp
    Controllers/LibraryController.h
    Controllers/PlaybackController.cpp
    Controllers/PlaybackController.h
    Controllers/PlaylistController.cpp
    Controllers/PlaylistController.h
    Models/LibraryModels.cpp
    Models/LibraryModels.h
    Models/PlayQueue.cpp
    Models/PlayQueue.h
    Services/HistoryRecorder.cpp
    Services/HistoryRecorder.h
    Services/LibraryScanner.cpp
    Services/LibraryScanner.h
    Services/M3uFile.cpp
    Services/MediaControlsLink.cpp
    Services/MediaControlsLink.h
    Services/M3uFile.h
    Services/QueueKeeper.cpp
    Services/QueueKeeper.h
    Services/StoreRunner.cpp
    Services/StoreRunner.h
)
set_target_properties(tempest_application PROPERTIES AUTOMOC ON)
target_link_libraries(tempest_application PUBLIC tempest_core)
