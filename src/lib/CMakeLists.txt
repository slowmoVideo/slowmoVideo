# Common include paths for all slowmoVideo targets:
# - src/ for includes like "lib/defs_sV.hpp" or "project/project_sV.h"
# - the build directory for the generated config.h and version.h
add_library(sVcommon INTERFACE)
target_include_directories(sVcommon INTERFACE
  ${PROJECT_SOURCE_DIR}/src
  ${PROJECT_BINARY_DIR}
)

add_library(sV STATIC
  defs_sV.cpp
  vector_sV.cpp
  shutter_sV.cpp
  intMatrix_sV.cpp
  interpolate_sV.cpp
  bezierTools_sV.cpp
  sourceField_sV.cpp
)
target_link_libraries(sV PUBLIC sVcommon sVflow Qt6::Core Qt6::Gui)

add_library(sVinfo STATIC
  videoInfo_sV.cpp
  avconvInfo_sV.cpp
)
target_link_libraries(sVinfo PUBLIC sVcommon Qt6::Core Qt6::Gui)

add_library(sVencode STATIC
  ffmpeg_writer.cpp
  video_enc.cpp
)
target_link_libraries(sVencode PUBLIC sVcommon sVflow sVinfo Qt6::Core Qt6::Gui)

add_library(sVflowtools STATIC
  flowTools_sV.cpp
  kernel_sV.cpp
)
target_link_libraries(sVflowtools PUBLIC sVcommon sVflow Qt6::Core)

add_library(sVvis STATIC
  flowVisualization_sV.cpp
)
target_link_libraries(sVvis PUBLIC sVcommon sVflow Qt6::Core Qt6::Gui)
