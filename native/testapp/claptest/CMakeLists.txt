# the CLAP file of the plug-in checks (claptest.cpp); build it by name: ninja al-clap-test
add_library(al-clap-test MODULE EXCLUDE_FROM_ALL claptest.cpp)
set_target_properties(al-clap-test PROPERTIES PREFIX "" OUTPUT_NAME "Fortuan Test" SUFFIX ".clap" CXX_VISIBILITY_PRESET hidden
  LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/CLAP)
