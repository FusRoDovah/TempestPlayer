tempest_add_layer(tempest_anime
    AniList.cpp
    AniList.h
    AniListAccount.cpp
    AniListAccount.h
    AniListClient.cpp
    AniListClient.h
    OnlineCast.cpp
    OnlineCast.h
    OnlineRelated.cpp
    OnlineRelated.h
)
set_target_properties(tempest_anime PROPERTIES AUTOMOC ON)
target_link_libraries(tempest_anime PUBLIC tempest_core PRIVATE Qt6::Network)
