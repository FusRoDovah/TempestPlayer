if(ANDROID)
    include(Android.cmake)
    return()
endif()

# Provides mpv::mpv from a pinned, prebuilt LGPL package.
#
# The upstream site deletes builds after about a month, so a copy is kept with this
# project's releases, under the tag "build-files". Set TEMPEST_MPV_ARCHIVE to use
# another copy; the hash is checked either way.
set(mpv_name mpv-dev-lgpl-x86_64-20261216-git-9880c3f7a5.7z)
set(mpv_sha256 c03114b621ffa2704042014060fab1c8c6418fa1afa27667b59f16d95ea0c46d)
set(TEMPEST_MPV_ARCHIVE
    "https://github.com/FusRoDovah/TempestPlayer/releases/download/build-files/${mpv_name};https://github.com/zhongfly/mpv-winbuild/releases/download/2026-12-16-9880c3f7a5/${mpv_name}"
    CACHE STRING "URLs or path of the libmpv package")

include(FetchContent)
FetchContent_Declare(mpv_package
    URL ${TEMPEST_MPV_ARCHIVE}
    URL_HASH SHA256=${mpv_sha256}
)
FetchContent_MakeAvailable(mpv_package)

# The package leaves this header out, although the DLL supports it.
configure_file(render_d3d11.h "${mpv_package_SOURCE_DIR}/include/mpv/render_d3d11.h" COPYONLY)

# The package was built with MinGW, so create the import library MSVC needs.
set(mpv_lib "${CMAKE_CURRENT_BINARY_DIR}/mpv.lib")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS mpv.def)
execute_process(
    COMMAND "${CMAKE_AR}" /nologo /machine:x64
        "/def:${CMAKE_CURRENT_SOURCE_DIR}/mpv.def" "/out:${mpv_lib}"
    COMMAND_ERROR_IS_FATAL ANY
    OUTPUT_QUIET
)

add_library(mpv::mpv SHARED IMPORTED GLOBAL)
set_target_properties(mpv::mpv PROPERTIES
    IMPORTED_LOCATION "${mpv_package_SOURCE_DIR}/libmpv-2.dll"
    IMPORTED_IMPLIB "${mpv_lib}"
    INTERFACE_INCLUDE_DIRECTORIES "${mpv_package_SOURCE_DIR}/include"
)

# Places the DLL next to an executable that uses it.
function(tempest_deploy_mpv target)
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "$<TARGET_FILE:mpv::mpv>" "$<TARGET_FILE_DIR:${target}>"
        VERBATIM
    )
endfunction()
