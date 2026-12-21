# Lets Qt read AVIF pictures, which some websites send as covers. Built into
# the program as a static Qt plugin: main.cpp imports AvifImagePlugin.
tempest_add_layer(tempest_images
    AvifImagePlugin.cpp
    AvifImagePlugin.h
)
set_target_properties(tempest_images PROPERTIES AUTOMOC ON)
target_compile_definitions(tempest_images PRIVATE QT_STATICPLUGIN)
target_link_libraries(tempest_images PUBLIC Qt6::Gui PRIVATE avif)
