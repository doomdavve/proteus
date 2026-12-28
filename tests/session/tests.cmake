# tests/session: registered from tests/tests.cmake in the project root's directory scope.

add_executable(validate_boat_sandbox_save tests/session/validate_boat_sandbox_save.c)
target_link_libraries(validate_boat_sandbox_save PRIVATE proteus_sandbox_save)
target_compile_options(validate_boat_sandbox_save PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME boat_sandbox_save COMMAND validate_boat_sandbox_save)
set_tests_properties(boat_sandbox_save PROPERTIES LABELS "cpu;quick")
# SV1h: discovery over build-tree directories and the SAVE row's confirmations.
add_executable(validate_boat_work_menu tests/session/validate_boat_work_menu.c)
target_link_libraries(validate_boat_work_menu PRIVATE proteus_work_save proteus_plugin_catalog)
target_compile_options(validate_boat_work_menu PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME boat_work_menu COMMAND validate_boat_work_menu ${CMAKE_CURRENT_BINARY_DIR}/work-menu-tests)
set_tests_properties(boat_work_menu PROPERTIES LABELS "cpu;quick")
# L3: the working harbour on its private local endpoint against the direct session.
add_executable(validate_boat_work_local tests/session/validate_boat_work_local.c)
target_link_libraries(validate_boat_work_local PRIVATE proteus_work_local proteus_scene
  proteus_plugin_catalog)
target_compile_options(validate_boat_work_local PRIVATE ${PROTEUS_WARNINGS})
proteus_add_case_tests(boat_work_local validate_boat_work_local LABELS core cpu)
# The work session's daylight clock: fixed ticks, save/resume and the idle autosave watch.
add_executable(validate_boat_work_clock tests/session/validate_boat_work_clock.c)
target_link_libraries(validate_boat_work_clock PRIVATE proteus_work_session proteus_plugin_catalog)
target_compile_options(validate_boat_work_clock PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME boat_work_clock COMMAND validate_boat_work_clock)
set_tests_properties(boat_work_clock PROPERTIES LABELS "cpu;quick")
add_executable(validate_boat_profile tests/session/validate_boat_profile.c)
add_executable(validate_boat_replay tests/session/validate_boat_replay.c)
target_link_libraries(validate_boat_profile PRIVATE proteus_boat_drive)
# Play-testing rates preserve fixed-tick physics.
add_executable(validate_boat_time_control tests/session/validate_boat_time_control.c)
target_link_libraries(validate_boat_time_control PRIVATE proteus_boat_session)
target_compile_options(validate_boat_time_control PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME boat_time_control COMMAND validate_boat_time_control)
# Adventure A3.4: the outer voyage's shelters, exposed water, arrival and recovery.
add_executable(validate_boat_voyage tests/session/validate_boat_voyage.c)
target_link_libraries(validate_boat_voyage PRIVATE proteus_boat_session)
target_compile_options(validate_boat_voyage PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME boat_voyage COMMAND validate_boat_voyage)
set_tests_properties(boat_voyage PROPERTIES PASS_REGULAR_EXPRESSION "boat_voyage=ok")
add_test(NAME boat_profile_records COMMAND validate_boat_profile)
add_test(NAME boat_replay COMMAND validate_boat_replay ${BOAT_REPLAY_TEST_DIR})
set_tests_properties(boat_replay PROPERTIES FIXTURES_SETUP boat_recording)

add_executable(validate_boat_radio tests/session/validate_boat_radio.c)
target_link_libraries(validate_boat_radio PRIVATE proteus_boat_session)
target_compile_options(validate_boat_radio PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME boat_radio COMMAND validate_boat_radio)
set_tests_properties(boat_radio PROPERTIES LABELS "core;cpu;quick")
add_test(NAME boat_radio.lofoten COMMAND validate_boat_radio
  ${PROJECT_SOURCE_DIR}/assets/worlds/lofoten/world.pack)
set_tests_properties(boat_radio.lofoten PROPERTIES LABELS "core;cpu")
add_executable(validate_boat_made_worlds tests/session/validate_boat_made_worlds.c)
target_link_libraries(validate_boat_made_worlds PRIVATE proteus_made_worlds)
target_compile_options(validate_boat_made_worlds PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME boat_made_worlds
  COMMAND validate_boat_made_worlds ${CMAKE_CURRENT_BINARY_DIR}/made-worlds-tests)
set_tests_properties(boat_made_worlds PROPERTIES LABELS "cpu;quick")
add_executable(validate_boat_calls tests/session/validate_boat_calls.c)
target_link_libraries(validate_boat_calls PRIVATE proteus_calls proteus_plugin_catalog)
target_compile_options(validate_boat_calls PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME boat_calls
  COMMAND validate_boat_calls ${CMAKE_CURRENT_BINARY_DIR}/calls-tests)
set_tests_properties(boat_calls PROPERTIES LABELS "cpu")
add_executable(validate_boat_chart_save tests/session/validate_boat_chart_save.c)
target_link_libraries(validate_boat_chart_save PRIVATE proteus_chart_save)
target_compile_options(validate_boat_chart_save PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME boat_chart_save
  COMMAND validate_boat_chart_save ${CMAKE_CURRENT_BINARY_DIR}/chart-save-tests)
set_tests_properties(boat_chart_save PROPERTIES LABELS "cpu;quick")
