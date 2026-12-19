tempest_add_layer(tempest_core
    Library/ArtistNames.cpp
    Library/ArtistNames.h
    Library/IFolderWatcher.h
    Library/ILibraryStore.h
    Library/IMediaFiles.h
    Library/IStore.h
    Library/IUserStore.h
    Library/IVideoFiles.h
    Library/LibraryTypes.h
    Library/UserTypes.h
    Models/EntityId.cpp
    Models/EntityId.h
    Playback/AudioTypes.h
    Playback/Chapters.cpp
    Playback/Chapters.h
    Playback/IMediaControls.h
    Playback/IPlaybackEngine.cpp
    Playback/IPlaybackEngine.h
    Playback/YouTubeLink.cpp
    Playback/YouTubeLink.h
    Presence/ICoverFinder.h
    Presence/IPresence.h
    Secrets/ISecretStore.h
    Settings/ISettingsStore.h
)
set_target_properties(tempest_core PROPERTIES AUTOMOC ON)
target_link_libraries(tempest_core PUBLIC Qt6::Core)
