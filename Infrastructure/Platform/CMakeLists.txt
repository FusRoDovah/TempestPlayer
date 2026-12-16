tempest_add_layer(tempest_media_controls_win
    WindowsMediaControls.cpp
    WindowsMediaControls.h
)
target_link_libraries(tempest_media_controls_win PUBLIC tempest_core PRIVATE runtimeobject shcore shlwapi)
