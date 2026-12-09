add_executable(UnitTests
  testFlowRW_sV.cpp
  testFlowField_sV.cpp
  testVector_sV.cpp
  testIntMatrix_sV.cpp
  testXmlProjectRW_sV.cpp
  testDefs_sV.cpp
  testShutterFunction_sV.cpp
  testProject_sV.cpp
  testNodeList_sV.cpp
  testMediaSink_sV.cpp
  testCacheLocation_sV.cpp
  testCache_sV.cpp
  testInterpolation_sV.cpp
  testRender_sV.cpp
  testBitDepth_sV.cpp
  testMediaSource_sV.cpp
  testPreviewLoader_sV.cpp
  testRecentProjects_sV.cpp
  testAll.cpp
)
target_link_libraries(UnitTests PRIVATE sVproj sVmedia sVflowtools Qt6::Test Qt6::Concurrent)

add_test(NAME UnitTests COMMAND UnitTests)
set_tests_properties(UnitTests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
