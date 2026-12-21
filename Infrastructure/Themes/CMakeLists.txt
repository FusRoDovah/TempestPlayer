tempest_add_layer(tempest_themes
    SharedThemeFolder.cpp
    SharedThemeFolder.h
)
set_target_properties(tempest_themes PROPERTIES AUTOMOC ON)
target_link_libraries(tempest_themes PUBLIC tempest_core Qt6::Gui)
