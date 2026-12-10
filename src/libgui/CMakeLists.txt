add_library(sVgui STATIC
  imageDisplay.cpp
  combinedShortcuts.cpp
)
target_link_libraries(sVgui PUBLIC sVcommon sVflow Qt6::Core Qt6::Gui Qt6::Widgets)
