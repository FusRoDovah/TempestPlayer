tempest_add_layer(tempest_discord
    DiscordIpc.cpp
    DiscordIpc.h
)
set_target_properties(tempest_discord PROPERTIES AUTOMOC ON)
target_link_libraries(tempest_discord PUBLIC tempest_core PRIVATE Qt6::Network)
