# Decoding and encoding with libav (spec 004): MediaInfo, frame index, MediaSource, proxy videos, MediaSink
add_library(sVmedia STATIC
  avUtil_sV.cpp
  mediaInfo_sV.cpp
  mediaSink_sV.cpp
  mediaRemux_sV.cpp
  mediaSource_sV.cpp
  proxy_sV.cpp
)
target_link_libraries(sVmedia
  PUBLIC sVcommon sV Qt6::Core Qt6::Gui ${OpenCV_LIBS}
  PRIVATE PkgConfig::LIBAV
)
target_include_directories(sVmedia PUBLIC ${OpenCV_INCLUDE_DIRS})
