add_executable(slowmoFlowEdit
  main.cpp
  mainwindow.cpp
  mainwindow.ui
  flowEditCanvas.cpp
  flowEditCanvas.ui
  shortcutListDialog.cpp
  shortcutListDialog.ui
)
target_link_libraries(slowmoFlowEdit PRIVATE sVgui sVflow sVvis sVflowtools Qt6::Widgets)

install(TARGETS slowmoFlowEdit RUNTIME DESTINATION bin)
