tempest_add_layer(tempest_backend_youtube
    YouTubeEngine.cpp
    YouTubeEngine.h
    YouTubePage.cpp
    YouTubePage.h
)
set_target_properties(tempest_backend_youtube PROPERTIES AUTOMOC ON)
target_link_libraries(tempest_backend_youtube PUBLIC tempest_core PRIVATE Qt6::Network)
