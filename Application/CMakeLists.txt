tempest_add_layer(tempest_application
    Controllers/LibraryController.cpp
    Controllers/LibraryController.h
    Controllers/PlaybackController.cpp
    Controllers/PlaybackController.h
    Models/LibraryModels.cpp
    Models/LibraryModels.h
    Services/LibraryScanner.cpp
    Services/LibraryScanner.h
)
set_target_properties(tempest_application PROPERTIES AUTOMOC ON)
target_link_libraries(tempest_application PUBLIC tempest_core)
