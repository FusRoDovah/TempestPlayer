tempest_add_layer(tempest_backend_mpv
    EqualizerChain.cpp
    EqualizerChain.h
    MpvHandle.cpp
    MpvHandle.h
    MpvPlaybackEngine.cpp
    MpvPlaybackEngine.h
    VideoProbe.cpp
    VideoProbe.h
)
set_target_properties(tempest_backend_mpv PROPERTIES AUTOMOC ON)
target_link_libraries(tempest_backend_mpv PUBLIC tempest_core mpv::mpv)

add_subdirectory(Quick)
