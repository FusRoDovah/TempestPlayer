# Answers one question: can libmpv draw into Qt Quick through Direct3D 11?
qt_add_executable(video_prototype main.cpp)
qt_add_resources(video_prototype "qml" PREFIX "/" FILES Main.qml)
target_link_libraries(video_prototype PRIVATE tempest_backend_mpv_quick dxgi psapi)
tempest_deploy_mpv(video_prototype)
