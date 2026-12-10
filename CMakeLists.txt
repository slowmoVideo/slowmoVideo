cmake_minimum_required(VERSION 3.25)

project(slowmoVideo LANGUAGES C CXX)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
  message(FATAL_ERROR "In-source builds are not allowed.")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

list(APPEND CMAKE_MODULE_PATH ${PROJECT_SOURCE_DIR}/cmake)


### Version from git ###

include(GetGitRevisionDescription)
git_describe(VERSION --dirty=-dev)

if(VERSION MATCHES "^v([0-9]+)\\.([0-9]+)(\\.([0-9]+))?(-[a-zA-Z0-9]+)?")
  set(PROJECT_VERSION_MAJOR "${CMAKE_MATCH_1}")
  set(PROJECT_VERSION_MINOR "${CMAKE_MATCH_2}")
  if(CMAKE_MATCH_4)
    set(PROJECT_VERSION_PATCH "${CMAKE_MATCH_4}")
  else()
    set(PROJECT_VERSION_PATCH "0")
  endif()
  set(PROJECT_VERSION_SHA1 "${CMAKE_MATCH_5}")
else()
  set(PROJECT_VERSION_MAJOR "0")
  set(PROJECT_VERSION_MINOR "6")
  set(PROJECT_VERSION_PATCH "0")
  set(PROJECT_VERSION_SHA1 "")
endif()
set(PROJECT_VERSION "${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}.${PROJECT_VERSION_PATCH}")
message(STATUS "Building slowmoVideo ${PROJECT_VERSION} (${VERSION})")


### Options ###

option(USE_DBUS "Build with D-Bus notification support" OFF)
include(CTest) # provides BUILD_TESTING


### Dependencies ###

set(SV_QT_COMPONENTS Core Gui Widgets Xml Concurrent Qml LinguistTools)
if(USE_DBUS)
  list(APPEND SV_QT_COMPONENTS DBus)
endif()
if(BUILD_TESTING)
  list(APPEND SV_QT_COMPONENTS Test)
endif()
find_package(Qt6 6.5 REQUIRED COMPONENTS ${SV_QT_COMPONENTS})
qt_standard_project_setup()
set(CMAKE_AUTORCC ON) # not enabled by qt_standard_project_setup

find_package(OpenCV 4 REQUIRED COMPONENTS core imgproc imgcodecs video)
message(STATUS "OpenCV ${OpenCV_VERSION}")

# Decoding and encoding link the ffmpeg libraries (spec 004); minimum ffmpeg 6.1 (Ubuntu 24.04).
find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBAV REQUIRED IMPORTED_TARGET
  libavformat>=60.16 libavcodec>=60.31 libavutil>=58.29 libswscale>=7.5)
message(STATUS "libavcodec ${LIBAV_libavcodec_VERSION}")

# slowmoVideo does not run the ffmpeg program; the unit tests use it to make test clips.
find_program(FFMPEG_EXECUTABLE ffmpeg)
if(NOT FFMPEG_EXECUTABLE)
  message(WARNING "ffmpeg program not found; the media unit tests will fail.")
endif()


### Compiler options ###

add_compile_options(-Wall -Wextra)


### Generated headers ###

configure_file(src/version.h.in version.h)
configure_file(src/config.h.in config.h)


### Targets ###

add_subdirectory(src/lib/libsvflow)
add_subdirectory(src/lib)
add_subdirectory(src/media)
add_subdirectory(src/interpolation)
add_subdirectory(src/libgui)
add_subdirectory(src/project)
add_subdirectory(src/slowmoUI)
if(BUILD_TESTING)
  add_subdirectory(src/unittests)
endif()
