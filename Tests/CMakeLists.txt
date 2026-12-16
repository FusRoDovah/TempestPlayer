function(tempest_add_test name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "SOURCES;LIBRARIES")
    qt_add_executable(${name} ${name}.cpp ${arg_SOURCES})
    target_link_libraries(${name} PRIVATE Qt6::Test ${arg_LIBRARIES})
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES
        TIMEOUT 60
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
endfunction()

tempest_add_test(tst_entityid LIBRARIES tempest_core)
tempest_add_test(tst_logging LIBRARIES tempest_logging)
tempest_add_test(tst_settings LIBRARIES tempest_settings)
tempest_add_test(tst_database LIBRARIES tempest_database)
tempest_add_test(tst_playbackengine
    SOURCES Support/FakePlaybackEngine.cpp Support/FakePlaybackEngine.h
    LIBRARIES tempest_core
)
if(WIN32)
    tempest_add_test(tst_secrets LIBRARIES tempest_platform_win)
endif()

# Configures a tiny project that breaks the layer rules and expects the check
# to name the offending link.
add_test(NAME tst_layercheck
    COMMAND ${CMAKE_COMMAND}
        -S "${CMAKE_CURRENT_SOURCE_DIR}/LayerCheck"
        -B "${CMAKE_CURRENT_BINARY_DIR}/LayerCheck"
)
set_tests_properties(tst_layercheck PROPERTIES
    PASS_REGULAR_EXPRESSION "Layer violation: tempest_core must not link tempest_database"
)
