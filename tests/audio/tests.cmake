# tests/audio: registered from tests/tests.cmake in the project root's directory scope.

add_executable(validate_xm
  tests/audio/validate_xm.c
  src/audio/xm_audio.c
)
target_include_directories(validate_xm PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/src
  ${raylib_SOURCE_DIR}/src
  ${raylib_SOURCE_DIR}/src/external
)
if(NOT MSVC)
  target_link_libraries(validate_xm PRIVATE m)
endif()
add_executable(validate_boat_audio tests/audio/validate_boat_audio.c src/audio/boat_audio.c)
target_include_directories(validate_boat_audio PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(validate_boat_audio PRIVATE raylib)
target_compile_options(validate_boat_audio PRIVATE
  $<$<C_COMPILER_ID:AppleClang,Clang,GNU>:-Wall;-Wextra;-Wpedantic>)
add_test(NAME boat_audio_is_valid COMMAND validate_boat_audio)
add_test(NAME starter_xm_is_valid
  COMMAND validate_xm ${CMAKE_CURRENT_SOURCE_DIR}/assets/music/starter.xm
)

add_test(NAME boating_xm_is_valid
  COMMAND validate_xm ${CMAKE_CURRENT_SOURCE_DIR}/assets/music/a-little-boat.xm --background)
add_test(NAME acid_xm_is_valid
  COMMAND validate_xm ${CMAKE_CURRENT_SOURCE_DIR}/assets/music/acid-wake.xm --acid)

add_executable(validate_music_package tests/audio/validate_music_package.c)
target_link_libraries(validate_music_package PRIVATE proteus_music_package)
target_compile_options(validate_music_package PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME music_package_is_valid COMMAND validate_music_package
  ${CMAKE_CURRENT_SOURCE_DIR}/plugins/music-audition
  ${CMAKE_CURRENT_SOURCE_DIR}/plugins/music-night-harbour
  ${CMAKE_CURRENT_SOURCE_DIR}/plugins/music-fjords
  ${CMAKE_CURRENT_SOURCE_DIR}/docs/examples/music-v1)
set_tests_properties(music_package_is_valid PROPERTIES LABELS "audio;cpu;quick")

add_executable(validate_music_scheduler tests/audio/validate_music_scheduler.c)
target_link_libraries(validate_music_scheduler PRIVATE proteus_music_package)
target_compile_options(validate_music_scheduler PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME music_scheduler_is_valid COMMAND validate_music_scheduler
  ${CMAKE_CURRENT_SOURCE_DIR}/plugins/music-audition
  ${CMAKE_CURRENT_SOURCE_DIR}/plugins/music-night-harbour
  ${CMAKE_CURRENT_SOURCE_DIR}/plugins/music-fjords
  ${CMAKE_CURRENT_SOURCE_DIR}/docs/examples/music-v1)
set_tests_properties(music_scheduler_is_valid PROPERTIES LABELS "audio;cpu;quick")

add_executable(validate_music_second_package tests/audio/validate_music_second_package.c)
target_link_libraries(validate_music_second_package PRIVATE proteus_music_runtime
  proteus_plugin_catalog)
if(NOT APPLE AND NOT MSVC)
  target_link_libraries(validate_music_second_package PRIVATE m)
endif()
target_compile_options(validate_music_second_package PRIVATE ${PROTEUS_WARNINGS})
get_target_property(_music_second_sdk_library proteus_music_runtime PROTEUS_SUNVOX_LIBRARY)
if(_music_second_sdk_library)
  target_compile_definitions(validate_music_second_package PRIVATE
    PROTEUS_TEST_SUNVOX_LIBRARY="${_music_second_sdk_library}")
endif()
add_test(NAME music_second_package_is_valid COMMAND validate_music_second_package)
set_tests_properties(music_second_package_is_valid PROPERTIES LABELS "audio;cpu;quick"
  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(validate_music_context tests/audio/validate_music_context.c)
target_link_libraries(validate_music_context PRIVATE proteus_plugin_data)
target_compile_options(validate_music_context PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME music_context_is_valid COMMAND validate_music_context)
set_tests_properties(music_context_is_valid PROPERTIES LABELS "audio;cpu;quick")

add_executable(validate_music_select tests/audio/validate_music_select.c
  apps/wake_velocity/boat_music_select.c)
target_link_libraries(validate_music_select PRIVATE proteus_music_runtime)
target_compile_options(validate_music_select PRIVATE ${PROTEUS_WARNINGS})
if(TARGET music_audition)
  target_compile_definitions(validate_music_select PRIVATE PROTEUS_EXPECT_SUNVOX_BACKEND=1)
else()
  target_compile_definitions(validate_music_select PRIVATE PROTEUS_EXPECT_SUNVOX_BACKEND=0)
endif()
add_test(NAME music_select_is_valid COMMAND validate_music_select)
set_tests_properties(music_select_is_valid PROPERTIES LABELS "audio;cpu;quick")

add_executable(validate_music_controller tests/audio/validate_music_controller.c
  apps/wake_velocity/wake_velocity_music_controller.c
  apps/wake_velocity/boat_music_select.c)
target_link_libraries(validate_music_controller PRIVATE proteus_music_runtime)
if(NOT APPLE AND NOT MSVC)
  target_link_libraries(validate_music_controller PRIVATE m)
endif()
target_compile_options(validate_music_controller PRIVATE ${PROTEUS_WARNINGS})
if(TARGET music_audition)
  get_target_property(_music_ctrl_sdk_library music_audition PROTEUS_SUNVOX_LIBRARY)
  target_compile_definitions(validate_music_controller PRIVATE
    PROTEUS_TEST_SUNVOX_LIBRARY="${_music_ctrl_sdk_library}")
endif()
add_test(NAME music_controller_is_valid COMMAND validate_music_controller)
set_tests_properties(music_controller_is_valid PROPERTIES LABELS "audio;cpu;quick")

if(TARGET music_audition)
  add_test(NAME music_audition_default_sdk COMMAND music_audition
    ${CMAKE_CURRENT_SOURCE_DIR}/plugins/music-fjords --no-audio --duration 1)
  set_tests_properties(music_audition_default_sdk PROPERTIES LABELS "audio;cpu;slow"
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
  get_target_property(_music_sdk_library music_audition PROTEUS_SUNVOX_LIBRARY)
  add_executable(validate_music_render tests/audio/validate_music_render.c)
  target_link_libraries(validate_music_render PRIVATE proteus_music_am1)
  target_compile_options(validate_music_render PRIVATE ${PROTEUS_WARNINGS})
  add_test(NAME music_render_is_valid COMMAND validate_music_render
    ${CMAKE_CURRENT_SOURCE_DIR}/plugins/music-audition "${_music_sdk_library}")
  set_tests_properties(music_render_is_valid PROPERTIES LABELS "audio;cpu;slow")

  add_executable(validate_music_am2_render tests/audio/validate_music_am2_render.c)
  target_link_libraries(validate_music_am2_render PRIVATE proteus_music_runtime)
  target_compile_options(validate_music_am2_render PRIVATE ${PROTEUS_WARNINGS})
  add_test(NAME music_am2_render_is_valid COMMAND validate_music_am2_render
    "${_music_sdk_library}" ${CMAKE_CURRENT_SOURCE_DIR}/plugins/music-audition)
  set_tests_properties(music_am2_render_is_valid PROPERTIES LABELS "audio;cpu;slow")

  add_executable(validate_music_bank_render tests/audio/validate_music_bank_render.c)
  target_link_libraries(validate_music_bank_render PRIVATE proteus_music_am1)
  if(NOT APPLE AND NOT MSVC)
    target_link_libraries(validate_music_bank_render PRIVATE m)
  endif()
  target_compile_options(validate_music_bank_render PRIVATE ${PROTEUS_WARNINGS})
  add_test(NAME music_bank_render_is_valid COMMAND validate_music_bank_render
    "${_music_sdk_library}")
  set_tests_properties(music_bank_render_is_valid PROPERTIES LABELS "audio;cpu;slow")
endif()

if(TARGET music_audition)
  add_test(NAME music_original_arrangement COMMAND ${Python3_EXECUTABLE}
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/audio/check_music_original.py
    $<TARGET_FILE:music_audition> ${CMAKE_CURRENT_SOURCE_DIR}/plugins/music-audition
    "${_music_sdk_library}" ${CMAKE_CURRENT_SOURCE_DIR}/assets/music/a-little-boat.xm)
  set_tests_properties(music_original_arrangement PROPERTIES LABELS "audio;cpu;slow")
endif()

if(TARGET music_audition)
  add_executable(music_reference tests/audio/music_reference.c)
  target_include_directories(music_reference PRIVATE ${PROJECT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/src
    ${raylib_SOURCE_DIR}/src ${raylib_SOURCE_DIR}/src/external)
  target_link_libraries(music_reference PRIVATE proteus_music_voice)
  if(NOT MSVC)
    target_link_libraries(music_reference PRIVATE m)
  endif()
  add_test(NAME music_original_articulation COMMAND ${Python3_EXECUTABLE}
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/audio/check_music_articulation.py
    $<TARGET_FILE:music_reference> $<TARGET_FILE:music_audition>
    ${CMAKE_CURRENT_SOURCE_DIR}/plugins/music-audition "${_music_sdk_library}"
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/music/a-little-boat.xm)
  set_tests_properties(music_original_articulation PROPERTIES LABELS "audio;cpu;slow")
endif()
