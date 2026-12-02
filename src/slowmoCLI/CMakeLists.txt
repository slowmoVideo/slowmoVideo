add_executable(slowmoInterpolate main.cpp)
target_link_libraries(slowmoInterpolate PRIVATE sV sVflow)

add_executable(slowmoVideoInfo videoInfo.cpp)
target_link_libraries(slowmoVideoInfo PRIVATE sVinfo sV)

install(TARGETS slowmoInterpolate slowmoVideoInfo RUNTIME DESTINATION bin)
