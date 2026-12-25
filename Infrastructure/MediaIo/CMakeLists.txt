tempest_add_layer(tempest_media_io
    ArtworkCache.cpp
    ArtworkCache.h
    MediaFiles.cpp
    MediaFiles.h
    NativePath.h
    TagReader.cpp
    TagReader.h
)
if(WIN32) # Replaces files with functions of Windows.
    target_sources(tempest_media_io PRIVATE TagWriter.cpp TagWriter.h)
endif()
target_link_libraries(tempest_media_io PUBLIC tempest_core PRIVATE Qt6::Gui TagLib::tag)
