# Additional clean files
cmake_minimum_required(VERSION 3.16)

if("${CONFIG}" STREQUAL "" OR "${CONFIG}" STREQUAL "RelWithDebInfo")
  file(REMOVE_RECURSE
  "mysql\\CMakeFiles\\QMYSQLDriverPlugin_autogen.dir\\AutogenUsed.txt"
  "mysql\\CMakeFiles\\QMYSQLDriverPlugin_autogen.dir\\ParseCache.txt"
  "mysql\\QMYSQLDriverPlugin_autogen"
  )
endif()
