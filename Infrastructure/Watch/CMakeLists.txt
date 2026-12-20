tempest_add_layer(tempest_watch
    TempestWatchFolder.cpp
    TempestWatchFolder.h
)
set_target_properties(tempest_watch PROPERTIES AUTOMOC ON)
target_link_libraries(tempest_watch PUBLIC tempest_core)
