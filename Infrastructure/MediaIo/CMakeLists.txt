tempest_add_layer(tempest_media_io
    ArtworkCache.cpp
    ArtworkCache.h
    MediaFiles.cpp
    MediaFiles.h
    NativePath.h
    TagReader.cpp
    TagReader.h
    TagWriter.cpp
    TagWriter.h
)
target_link_libraries(tempest_media_io PUBLIC tempest_core PRIVATE Qt6::Gui TagLib::tag)
