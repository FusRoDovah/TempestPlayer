tempest_add_layer(tempest_database
    Database.cpp
    Database.h
    Migrator.cpp
    Migrator.h
    SqliteLibraryStore.cpp
    SqliteLibraryStore.h
)
qt_add_resources(tempest_database "migrations"
    PREFIX "/tempest"
    FILES Migrations/001_initial.sql
)
target_link_libraries(tempest_database
    PUBLIC tempest_core
    PRIVATE unofficial::sqlite3::sqlite3
)
