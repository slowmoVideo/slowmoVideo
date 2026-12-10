add_library(sVproj STATIC
  project_sV.cpp
  cacheLocation_sV.cpp
  cache_sV.cpp
  diskCache_sV.cpp
  projectPreferences_sV.cpp
  renderPreferences_sV.cpp
  tag_sV.cpp
  node_sV.cpp
  nodeList_sV.cpp
  curveEdit_sV.cpp
  segment_sV.cpp
  segmentList_sV.cpp
  nodeHandle_sV.cpp
  renderTask_sV.cpp
  xmlProjectRW_sV.cpp
  abstractFrameSource_sV.cpp
  imagesFrameSource_sV.cpp
  videoFrameSource_sV.cpp
  emptyFrameSource_sV.cpp
  abstractRenderTarget_sV.cpp
  imagesRenderTarget_sV.cpp
  abstractFlowSource_sV.cpp
  flowSourceOpenCV_sV.cpp
  interpolator_sV.cpp
  previewInterpolator_sV.cpp
  previewLoader_sV.cpp
  recentProjects_sV.cpp
  shutterFunction_sV.cpp
  shutterFunctionList_sV.cpp
  shutterPreset_sV.cpp
  motionBlur_sV.cpp
  canvasObject_sV.h
  exportVideoRenderTarget.cpp
  renderRecord_sV.cpp
)
target_link_libraries(sVproj PUBLIC
  sV sVflow sVmedia sVinterp
  Qt6::Core Qt6::Gui Qt6::Xml Qt6::Qml Qt6::Concurrent
  ${OpenCV_LIBS}
)
target_include_directories(sVproj PUBLIC ${OpenCV_INCLUDE_DIRS})
