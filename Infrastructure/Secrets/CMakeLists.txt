if(ANDROID)
    tempest_add_layer(tempest_platform_android
        AndroidKeyStore.cpp
        AndroidKeyStore.h
    )
    target_link_libraries(tempest_platform_android PUBLIC tempest_core)
    return()
endif()

tempest_add_layer(tempest_platform_win
    CredentialManagerStore.cpp
    CredentialManagerStore.h
)
target_link_libraries(tempest_platform_win PUBLIC tempest_core PRIVATE advapi32)
