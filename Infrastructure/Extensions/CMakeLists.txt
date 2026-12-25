if(WIN32)
    set(TEMPEST_CRYPTO bcrypt)
else()
    set(TEMPEST_CRYPTO OpenSSL::Crypto)
endif()
tempest_add_layer(tempest_extensions
    Cipher.cpp
    Cipher.h
    HtmlDocument.cpp
    HtmlDocument.h
    HtmlSelector.cpp
    HtmlSelector.h
    MangayomiExtensions.cpp
    MangayomiExtensions.h
    ScriptRuntime.cpp
    ScriptRuntime.h
    StremioAddons.cpp
    StremioAddons.h
)
set_target_properties(tempest_extensions PROPERTIES AUTOMOC ON)
target_link_libraries(tempest_extensions
    PUBLIC tempest_core
    PRIVATE Qt6::Network qjs lexbor::lexbor ${TEMPEST_CRYPTO}
)
qt_add_resources(tempest_extensions extension_scripts PREFIX /tempest/extensions FILES Prelude.js)
