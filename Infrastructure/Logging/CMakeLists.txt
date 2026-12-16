tempest_add_layer(tempest_logging
    FileLogger.cpp
    FileLogger.h
    Redaction.cpp
    Redaction.h
)
target_link_libraries(tempest_logging PUBLIC tempest_core)
