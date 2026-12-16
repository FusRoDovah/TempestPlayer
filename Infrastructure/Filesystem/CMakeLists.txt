tempest_add_layer(tempest_filesystem
    WindowsFolderWatcher.cpp
    WindowsFolderWatcher.h
)
target_link_libraries(tempest_filesystem PUBLIC tempest_core)
