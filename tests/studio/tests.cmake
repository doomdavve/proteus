# tests/studio: registered from tests/tests.cmake in the project root's directory scope.

# The tool catalogue (tools/catalog.json) and the ./studio launcher. No builds, no windows.
add_test(NAME studio COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/studio/test_studio.py)
set_tests_properties(studio PROPERTIES LABELS "cpu;quick"
  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})

# The catalogue examples marked `test`, run against this build's tools. Slow lane.
add_test(NAME studio_examples COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/studio/test_examples.py --build-dir ${CMAKE_CURRENT_BINARY_DIR})
# Tools look for the native library in build/ otherwise, and the Mac release builds elsewhere.
set_tests_properties(studio_examples PROPERTIES TIMEOUT 300
  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
  ENVIRONMENT "PROTEUS_WORLDGEN=$<TARGET_FILE:worldgen>")
# The root's lane loop runs after this file and would call it quick: set the labels after it.
cmake_language(DEFER CALL set_property TEST studio_examples PROPERTY LABELS cpu slow)
