add_executable(slowmoRenderer
  rendererMain.cpp
  slowmoRenderer_sV.cpp
)
target_link_libraries(slowmoRenderer PRIVATE sVproj Qt6::Widgets)

install(TARGETS slowmoRenderer RUNTIME DESTINATION bin)
