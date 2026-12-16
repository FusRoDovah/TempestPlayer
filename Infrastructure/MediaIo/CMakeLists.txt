tempest_add_layer(tempest_media_io
    ArtworkCache.cpp
    ArtworkCache.h
    MediaFiles.cpp
    MediaFiles.h
    TagReader.cpp
    TagReader.h
)
target_link_libraries(tempest_media_io PUBLIC tempest_core PRIVATE Qt6::Gui TagLib::tag)
