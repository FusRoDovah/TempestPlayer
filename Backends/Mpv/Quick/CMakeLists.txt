tempest_add_layer(tempest_backend_mpv_quick
    MpvVideoItem.cpp
    MpvVideoItem.h
    MpvVideoNode.cpp
    MpvVideoNode.h
)
set_target_properties(tempest_backend_mpv_quick PROPERTIES AUTOMOC ON)
target_link_libraries(tempest_backend_mpv_quick PUBLIC tempest_backend_mpv Qt6::Quick PRIVATE d3d11)
