# tests/platform: registered from tests/tests.cmake in the project root's directory scope.

add_executable(validate_frame_pacer tests/platform/validate_frame_pacer.c)
target_link_libraries(validate_frame_pacer PRIVATE proteus_frame_pacer)
target_compile_options(validate_frame_pacer PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME frame_pacer COMMAND validate_frame_pacer)

add_executable(validate_boat_capture tests/platform/validate_boat_capture.c
  apps/wake_velocity/wake_velocity_performance.c src/platform/boat_capture.c)
target_include_directories(validate_boat_capture PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/src "${CMAKE_CURRENT_BINARY_DIR}/generated")
if(NOT WIN32)
  target_link_libraries(validate_boat_capture PRIVATE m)
endif()
target_compile_options(validate_boat_capture PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME boat_capture COMMAND validate_boat_capture ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(boat_capture PROPERTIES LABELS "cpu")
add_executable(validate_boat_file tests/platform/validate_boat_file.c)
target_link_libraries(validate_boat_file PRIVATE proteus_file)
target_compile_options(validate_boat_file PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME boat_file COMMAND validate_boat_file ${CMAKE_CURRENT_BINARY_DIR}/file-tests)
set_tests_properties(boat_file PROPERTIES LABELS "cpu;quick")

file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/image-tests)
add_executable(validate_boat_image tests/platform/validate_boat_image.c)
target_link_libraries(validate_boat_image PRIVATE proteus_image)
target_compile_options(validate_boat_image PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME boat_image COMMAND validate_boat_image
  ${CMAKE_CURRENT_BINARY_DIR}/image-tests ${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts)
set_tests_properties(boat_image PROPERTIES LABELS "cpu;quick")

add_executable(validate_boat_bmfont tests/platform/validate_boat_bmfont.c)
target_link_libraries(validate_boat_bmfont PRIVATE proteus_bmfont)
target_compile_options(validate_boat_bmfont PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME boat_bmfont COMMAND validate_boat_bmfont
  ${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts)
set_tests_properties(boat_bmfont PROPERTIES LABELS "cpu;quick")

add_executable(validate_host_input tests/platform/validate_host_input.c)
target_link_libraries(validate_host_input PRIVATE proteus_host_input)
target_compile_options(validate_host_input PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME host_input COMMAND validate_host_input)
set_tests_properties(host_input PROPERTIES LABELS "cpu;quick")

if(NOT EMSCRIPTEN)
  add_executable(validate_sdl_shell tests/platform/validate_sdl_shell.c)
  target_link_libraries(validate_sdl_shell PRIVATE proteus_sdl_shell SDL3::SDL3-static)
  target_compile_options(validate_sdl_shell PRIVATE ${PROTEUS_WARNINGS})
  add_test(NAME sdl_shell COMMAND validate_sdl_shell)
  set_tests_properties(sdl_shell PROPERTIES LABELS "cpu;quick")
  # SDL's dummy driver stands in for a device.
  add_executable(validate_sdl_audio tests/platform/validate_sdl_audio.c)
  target_link_libraries(validate_sdl_audio PRIVATE proteus_sdl_audio SDL3::SDL3-static)
  target_compile_options(validate_sdl_audio PRIVATE ${PROTEUS_WARNINGS})
  add_test(NAME sdl_audio COMMAND validate_sdl_audio)
  set_tests_properties(sdl_audio PROPERTIES LABELS "audio;cpu;quick")
  if(PROTEUS_GPU_TESTS)
    add_test(NAME sdl_shell_window COMMAND validate_sdl_shell --window)
    set_tests_properties(sdl_shell_window PROPERTIES LABELS "gpu" TIMEOUT 30)
  endif()
endif()
