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

find_package(OpenCV 4 REQUIRED COMPONENTS core imgproc video optflow)
message(STATUS "OpenCV ${OpenCV_VERSION}")

# ffmpeg is used as an external program at runtime (see binaries/ffmpeg in the settings).
find_program(FFMPEG_EXECUTABLE ffmpeg)
if(NOT FFMPEG_EXECUTABLE)
  message(WARNING "ffmpeg not found. slowmoVideo builds, but needs ffmpeg at runtime.")
endif()


### Compiler options ###

add_compile_options(-Wall -Wextra)


### Generated headers ###

configure_file(src/version.h.in version.h)
configure_file(src/config.h.in config.h)


### Targets ###

# The libsvflow submodule still declares cmake_minimum_required(VERSION 3.0),
# which CMake 4 rejects. Remove this once the submodule is updated.
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
add_subdirectory(src/lib/libsvflow)
unset(CMAKE_POLICY_VERSION_MINIMUM)
add_subdirectory(src/lib)
add_subdirectory(src/libgui)
add_subdirectory(src/project)
add_subdirectory(src/slowmoCLI)
add_subdirectory(src/slowmoUI)
add_subdirectory(src/slowmoFlowEdit)
add_subdirectory(src/slowmoRenderer)
add_subdirectory(src/visualizeFlow)
if(BUILD_TESTING)
  add_subdirectory(src/unittests)
endif()
