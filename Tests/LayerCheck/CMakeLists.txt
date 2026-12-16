cmake_minimum_required(VERSION 3.25)
project(LayerCheck LANGUAGES CXX)

include("${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/Layers.cmake")

file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/empty.cpp" "")
tempest_add_layer(tempest_database "${CMAKE_CURRENT_BINARY_DIR}/empty.cpp")
tempest_add_layer(tempest_core "${CMAKE_CURRENT_BINARY_DIR}/empty.cpp")
target_link_libraries(tempest_core PRIVATE tempest_database)
tempest_check_layers()
