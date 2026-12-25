if(ANDROID)
    tempest_add_layer(tempest_backend_mpv_quick
        MpvVideoSurface.cpp
        MpvVideoSurface.h
    )
    target_link_libraries(tempest_backend_mpv_quick PUBLIC tempest_backend_mpv Qt6::Quick)
else()
    tempest_add_layer(tempest_backend_mpv_quick
        MpvVideoItem.cpp
        MpvVideoItem.h
        MpvVideoNode.cpp
        MpvVideoNode.h
    )
    target_link_libraries(tempest_backend_mpv_quick PUBLIC tempest_backend_mpv Qt6::Quick PRIVATE d3d11)
endif()
set_target_properties(tempest_backend_mpv_quick PROPERTIES AUTOMOC ON)
