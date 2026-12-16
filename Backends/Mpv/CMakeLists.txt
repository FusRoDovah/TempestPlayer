tempest_add_layer(tempest_backend_mpv
    MpvHandle.cpp
    MpvHandle.h
)
target_link_libraries(tempest_backend_mpv PUBLIC tempest_core mpv::mpv)

add_subdirectory(Quick)
