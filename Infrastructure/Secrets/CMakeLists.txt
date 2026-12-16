tempest_add_layer(tempest_platform_win
    CredentialManagerStore.cpp
    CredentialManagerStore.h
)
target_link_libraries(tempest_platform_win PUBLIC tempest_core PRIVATE advapi32)
