# Additional clean files
cmake_minimum_required(VERSION 3.16)

if("${CONFIG}" STREQUAL "" OR "${CONFIG}" STREQUAL "Debug")
  file(REMOVE_RECURSE
  "CMakeFiles\\generator_add_graphs_autogen.dir\\AutogenUsed.txt"
  "CMakeFiles\\generator_add_graphs_autogen.dir\\ParseCache.txt"
  "generator_add_graphs_autogen"
  )
endif()
