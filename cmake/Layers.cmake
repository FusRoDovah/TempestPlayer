# Which libraries each layer may link. This is the single place where the
# architecture's dependency rules live; tempest_check_layers() enforces them.
set(TEMPEST_ALLOWED_tempest_core         Qt6::Core)
set(TEMPEST_ALLOWED_tempest_application  tempest_core Qt6::Core)
set(TEMPEST_ALLOWED_tempest_presentation tempest_core tempest_application Qt6::Core Qt6::Qml Qt6::Quick)
set(TEMPEST_ALLOWED_tempest_logging      tempest_core Qt6::Core)
set(TEMPEST_ALLOWED_tempest_settings     tempest_core Qt6::Core)
set(TEMPEST_ALLOWED_tempest_database     tempest_core Qt6::Core unofficial::sqlite3::sqlite3)
set(TEMPEST_ALLOWED_tempest_media_io     tempest_core Qt6::Core Qt6::Gui TagLib::tag)
set(TEMPEST_ALLOWED_tempest_filesystem   tempest_core Qt6::Core)
set(TEMPEST_ALLOWED_tempest_platform_win tempest_core Qt6::Core advapi32)
set(TEMPEST_ALLOWED_tempest_media_controls_win tempest_core Qt6::Core runtimeobject shcore shlwapi)
set(TEMPEST_ALLOWED_tempest_discord      tempest_core Qt6::Core Qt6::Network)
set(TEMPEST_ALLOWED_tempest_backend_mpv  tempest_core Qt6::Core mpv::mpv)
set(TEMPEST_ALLOWED_tempest_covers       tempest_core Qt6::Core Qt6::Network)
# Only in the personal build; see TEMPEST_WITH_SPOTIFY.
set(TEMPEST_ALLOWED_tempest_spotify      tempest_core tempest_application Qt6::Core Qt6::Network)
set(TEMPEST_ALLOWED_tempest_backend_youtube tempest_core Qt6::Core Qt6::Network)
set(TEMPEST_ALLOWED_tempest_backend_mpv_quick tempest_backend_mpv Qt6::Quick d3d11)

# Creates a static library whose own folder is its public include folder, so
# headers are only reachable through a declared link.
function(tempest_add_layer name)
    if(NOT DEFINED TEMPEST_ALLOWED_${name})
        message(FATAL_ERROR "${name} has no dependency rule in cmake/Layers.cmake")
    endif()
    add_library(${name} STATIC ${ARGN})
    target_include_directories(${name} PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
    set_property(GLOBAL APPEND PROPERTY TEMPEST_LAYERS ${name})
endfunction()

function(tempest_check_layers)
    get_property(layers GLOBAL PROPERTY TEMPEST_LAYERS)
    foreach(layer IN LISTS layers)
        get_target_property(links ${layer} LINK_LIBRARIES)
        get_target_property(interface_links ${layer} INTERFACE_LINK_LIBRARIES)
        foreach(item IN LISTS links interface_links)
            string(REGEX REPLACE "^\\$<LINK_ONLY:(.*)>$" "\\1" item "${item}")
            # Skip "not found" results, CMake directory markers, and the object
            # libraries Qt creates for a layer's own embedded resources.
            if(item MATCHES "-NOTFOUND$|^::@" OR item MATCHES "${layer}_resources_")
                continue()
            endif()
            if(NOT item IN_LIST TEMPEST_ALLOWED_${layer})
                message(FATAL_ERROR "Layer violation: ${layer} must not link ${item}")
            endif()
        endforeach()
    endforeach()
endfunction()
