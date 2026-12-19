tempest_add_layer(tempest_database
    Database.cpp
    Database.h
    Migrator.cpp
    Migrator.h
    SqliteLibraryStore.cpp
    SqliteLibraryStore.h
    SqliteStore.cpp
    SqliteStore.h
    SqliteUserStore.cpp
    SqliteUserStore.h
    TrackQuery.cpp
    TrackQuery.h
)
qt_add_resources(tempest_database "migrations"
    PREFIX "/tempest"
    FILES
        Migrations/001_initial.sql
        Migrations/002_history_source.sql
        Migrations/003_watched.sql
        Migrations/004_reread_artists.sql
)
target_link_libraries(tempest_database
    PUBLIC tempest_core
    PRIVATE unofficial::sqlite3::sqlite3
)
