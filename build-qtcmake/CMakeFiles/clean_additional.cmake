# Additional clean files
cmake_minimum_required(VERSION 3.16)

if("${CONFIG}" STREQUAL "" OR "${CONFIG}" STREQUAL "")
  file(REMOVE_RECURSE
  "CMakeFiles\\IndustrialTestTool_autogen.dir\\AutogenUsed.txt"
  "CMakeFiles\\IndustrialTestTool_autogen.dir\\ParseCache.txt"
  "IndustrialTestTool_autogen"
  )
endif()
