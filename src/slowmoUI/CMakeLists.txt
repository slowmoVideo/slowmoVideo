# One program for everything (#181): the GUI, `slowmoVideo render` and `slowmoVideo flowedit`
add_executable(slowmoVideo
  main.cpp
  mainwindow.cpp
  canvas.cpp
  canvasTools.cpp
  nodeDock.cpp
  flowEdit/flowEditWindow.cpp
  flowEdit/flowEditCanvas.cpp
  flowEdit/shortcutListDialog.cpp
  render/renderCommand.cpp
  frameMonitor.cpp
  renderPreview.cpp
  playback.cpp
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
  dialogues/cacheDialog.cpp
  notificator.cpp
  logbrowserdialog.cpp

  mainwindow.ui
  canvas.ui
  frameMonitor.ui
  renderPreview.ui
  flowEdit/flowEditWindow.ui
  flowEdit/flowEditCanvas.ui
  flowEdit/shortcutListDialog.ui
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
target_include_directories(slowmoVideo PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}
  ${CMAKE_CURRENT_SOURCE_DIR}/dialogues
  ${CMAKE_CURRENT_SOURCE_DIR}/flowEdit
)

target_link_libraries(slowmoVideo PRIVATE
  sVproj sVvis sVgui sVflow sVflowtools
  Qt6::Widgets Qt6::Concurrent
)
if(USE_DBUS)
  target_link_libraries(slowmoVideo PRIVATE Qt6::DBus)
endif()

# Translations: .qm files are generated from the .ts files and embedded under :/i18n
qt_add_translations(slowmoVideo
  TS_FILES
    ${PROJECT_SOURCE_DIR}/src/tr/slowmoVideo_de.ts
    ${PROJECT_SOURCE_DIR}/src/tr/slowmoVideo_fr.ts
    ${PROJECT_SOURCE_DIR}/src/tr/slowmoVideo_it.ts
    ${PROJECT_SOURCE_DIR}/src/tr/slowmoVideo_nl.ts
  RESOURCE_PREFIX /i18n
)

install(TARGETS slowmoVideo RUNTIME DESTINATION bin)

# Desktop entry
file(WRITE "${PROJECT_BINARY_DIR}/slowmoVideo.desktop"
"[Desktop Entry]
Type=Application
Name=slowmoVideo
GenericName=Slow-motion video
Comment=Create slow-motion videos with optical flow
Exec=slowmoVideo %f
Icon=slowmoVideo
Terminal=false
Categories=Qt;AudioVideo;Video;
")
install(FILES res/AppIcon-256.png DESTINATION share/icons/hicolor/256x256/apps RENAME slowmoVideo.png)
install(FILES ${PROJECT_BINARY_DIR}/slowmoVideo.desktop DESTINATION share/applications)
