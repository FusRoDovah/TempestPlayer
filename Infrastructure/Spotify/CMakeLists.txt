tempest_add_layer(tempest_spotify
    SpotifyApi.cpp
    SpotifyApi.h
    SpotifyAuth.cpp
    SpotifyAuth.h
    SpotifyController.cpp
    SpotifyController.h
    SpotifyEngine.cpp
    SpotifyEngine.h
)
set_target_properties(tempest_spotify PROPERTIES AUTOMOC ON)
target_link_libraries(tempest_spotify PUBLIC tempest_core tempest_application Qt6::Network)
