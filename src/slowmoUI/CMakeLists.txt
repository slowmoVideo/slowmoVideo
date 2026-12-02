add_executable(slowmoUI
  main.cpp
  mainwindow.cpp
  canvas.cpp
  canvasTools.cpp
  nodeDock.cpp
  flowEditCanvas.cpp
  frameMonitor.cpp
  renderPreview.cpp
  dialogues/newProjectDialog.cpp
  dialogues/preferencesDialog.cpp
  dialogues/projectPreferencesDialog.cpp
  dialogues/progressDialog.cpp
  dialogues/renderingDialog.cpp
  dialogues/shutterFunctionDialog.cpp
  dialogues/shutterFunctionFrame.cpp
  dialogues/flowExaminer.cpp
  dialogues/tagAddDialog.cpp
  dialogues/aboutDialog.cpp
  notificator.cpp
  logbrowserdialog.cpp

  mainwindow.ui
  canvas.ui
  frameMonitor.ui
  renderPreview.ui
  flowEditCanvas.ui
  dialogues/newProjectDialog.ui
  dialogues/preferencesDialog.ui
  dialogues/projectPreferencesDialog.ui
  dialogues/progressDialog.ui
  dialogues/renderingDialog.ui
  dialogues/shutterFunctionDialog.ui
  dialogues/flowExaminer.ui
  dialogues/tagAddDialog.ui
  dialogues/aboutDialog.ui

  resources.qrc
)

# Promoted widgets in the .ui files include their headers without a path.
target_include_directories(slowmoUI PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}
  ${CMAKE_CURRENT_SOURCE_DIR}/dialogues
)

target_link_libraries(slowmoUI PRIVATE
  sVproj sVvis sVgui sVflow sVflowtools
  Qt6::Widgets Qt6::Concurrent
)
if(USE_DBUS)
  target_link_libraries(slowmoUI PRIVATE Qt6::DBus)
endif()

# Translations: .qm files are generated from the .ts files and embedded under :/i18n
qt_add_translations(slowmoUI
  TS_FILES
    ${PROJECT_SOURCE_DIR}/src/tr/slowmoVideo_de.ts
    ${PROJECT_SOURCE_DIR}/src/tr/slowmoVideo_fr.ts
    ${PROJECT_SOURCE_DIR}/src/tr/slowmoVideo_it.ts
    ${PROJECT_SOURCE_DIR}/src/tr/slowmoVideo_nl.ts
  RESOURCE_PREFIX /i18n
)

install(TARGETS slowmoUI RUNTIME DESTINATION bin)

# Desktop entry
file(WRITE "${PROJECT_BINARY_DIR}/slowmoUI.desktop"
"[Desktop Entry]
Type=Application
Name=slowmoVideo
GenericName=Slow-motion video
Comment=Create slow-motion videos with optical flow
Exec=slowmoUI %f
Icon=slowmoUI
Terminal=false
Categories=Qt;AudioVideo;Video;
")
install(FILES res/AppIcon-256.png DESTINATION share/icons/hicolor/256x256/apps RENAME slowmoUI.png)
install(FILES ${PROJECT_BINARY_DIR}/slowmoUI.desktop DESTINATION share/applications)
