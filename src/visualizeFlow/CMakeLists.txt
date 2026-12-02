add_executable(slowmoVisualizeFlow visualizeFlow.cpp)
target_link_libraries(slowmoVisualizeFlow PRIVATE sVvis sVflowtools)

install(TARGETS slowmoVisualizeFlow RUNTIME DESTINATION bin)
