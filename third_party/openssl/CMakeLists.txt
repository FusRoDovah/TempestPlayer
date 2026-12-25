# OpenSSL for Android, which Qt needs for https there and which does the AES of
# the extensions. Built by KDAB as Qt recommends, at a fixed commit.
set(TEMPEST_OPENSSL_DIR "" CACHE PATH "A checkout of KDAB/android_openssl at that commit")
if(NOT TEMPEST_OPENSSL_DIR)
    include(FetchContent)
    FetchContent_Declare(android_openssl
        GIT_REPOSITORY https://github.com/KDAB/android_openssl.git
        GIT_TAG b71f1470962019bd89534a2919f5925f93bc5779
    )
    FetchContent_MakeAvailable(android_openssl)
    set(TEMPEST_OPENSSL_DIR "${android_openssl_SOURCE_DIR}")
endif()

foreach(library Crypto SSL)
    string(TOLOWER ${library} file)
    add_library(OpenSSL::${library} SHARED IMPORTED GLOBAL)
    set_target_properties(OpenSSL::${library} PROPERTIES
        IMPORTED_LOCATION "${TEMPEST_OPENSSL_DIR}/ssl_3/${ANDROID_ABI}/lib${file}_3.so"
        INTERFACE_INCLUDE_DIRECTORIES "${TEMPEST_OPENSSL_DIR}/ssl_3/include"
    )
endforeach()
