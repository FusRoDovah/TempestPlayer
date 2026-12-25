# Provides mpv::mpv for Android from a pinned, prebuilt LGPL package: one library
# with FFmpeg inside, for each processor type.
#
# github.com/media-kit/libmpv-android-video-build, variant "full". Its mpv is
# v0.36.0-549-g78d43740f5; the headers in android/ are of that commit.
set(mpv_release https://github.com/media-kit/libmpv-android-video-build/releases/download/v1.1.11)
set(mpv_sha256_arm64-v8a cdb54c5cf24725623ca717bbbd6d991031d625a377460bd128f19c2dffe189bd)
set(mpv_sha256_x86_64 848936cfd7333077f21759adaca4a9e1a5647891da2e42ab211c5bdc30f4535d)
if(NOT DEFINED mpv_sha256_${ANDROID_ABI})
    message(FATAL_ERROR "There is no libmpv for ${ANDROID_ABI}")
endif()

include(FetchContent)
FetchContent_Declare(mpv_package
    URL "${mpv_release}/full-${ANDROID_ABI}.jar"
    URL_HASH SHA256=${mpv_sha256_${ANDROID_ABI}}
    DOWNLOAD_NAME mpv.zip
)
FetchContent_MakeAvailable(mpv_package)

# CMake leaves out the only folder at the top of an archive, "lib".
add_library(mpv::mpv SHARED IMPORTED GLOBAL)
set_target_properties(mpv::mpv PROPERTIES
    IMPORTED_LOCATION "${mpv_package_SOURCE_DIR}/${ANDROID_ABI}/libmpv.so"
    INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/android"
)
