# Interpolation core (spec 006): plain C++ and OpenCV, no Qt, so that other hosts can use it (#173)
add_library(sVinterp STATIC
  frameInterpolator_sV.cpp
)
target_include_directories(sVinterp PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${OpenCV_INCLUDE_DIRS})
target_link_libraries(sVinterp PUBLIC opencv_core opencv_imgproc)
