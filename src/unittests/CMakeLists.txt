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
  testAvconvInfo_sV.cpp
  testCacheLocation_sV.cpp
  testMediaSource_sV.cpp
  testAll.cpp
)
target_link_libraries(UnitTests PRIVATE sVproj sVmedia sVinfo sVflowtools Qt6::Test Qt6::Concurrent)

add_test(NAME UnitTests COMMAND UnitTests)
set_tests_properties(UnitTests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
