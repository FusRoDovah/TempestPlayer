tempest_add_layer(tempest_lyrics
    LrclibLyrics.cpp
    LrclibLyrics.h
)
set_target_properties(tempest_lyrics PROPERTIES AUTOMOC ON)
target_link_libraries(tempest_lyrics PUBLIC tempest_core PRIVATE Qt6::Network)
