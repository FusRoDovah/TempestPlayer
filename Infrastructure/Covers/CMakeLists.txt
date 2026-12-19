tempest_add_layer(tempest_covers
    CoverArtArchive.cpp
    CoverArtArchive.h
    DeezerCovers.cpp
    DeezerCovers.h
)
set_target_properties(tempest_covers PROPERTIES AUTOMOC ON)
target_link_libraries(tempest_covers PUBLIC tempest_core PRIVATE Qt6::Network)
