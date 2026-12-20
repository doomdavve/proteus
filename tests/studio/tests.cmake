# tests/studio: registered from tests/tests.cmake in the project root's directory scope.

# The tool catalogue (tools/catalog.json) and the ./studio launcher. No builds, no windows.
add_test(NAME studio COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/studio/test_studio.py)
set_tests_properties(studio PROPERTIES LABELS "cpu;quick"
  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
