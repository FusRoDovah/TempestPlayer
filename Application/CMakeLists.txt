tempest_add_layer(tempest_application
    Controllers/PlaybackController.cpp
    Controllers/PlaybackController.h
    Services/LibraryScanner.cpp
    Services/LibraryScanner.h
)
set_target_properties(tempest_application PROPERTIES AUTOMOC ON)
target_link_libraries(tempest_application PUBLIC tempest_core)
