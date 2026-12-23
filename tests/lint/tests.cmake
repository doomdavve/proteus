# tests/lint: registered from tests/tests.cmake in the project root's directory scope.

if(NOT EMSCRIPTEN)
  # PD5: compiled selection is gone from production sources and executables; fixtures are test-only.
  add_test(NAME compiled_selection_guard COMMAND ${Python3_EXECUTABLE}
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/lint/check_compiled_selection.py
    --source-dir ${CMAKE_CURRENT_SOURCE_DIR} --nm ${CMAKE_NM}
    --binary $<TARGET_FILE:wake_velocity> --binary $<TARGET_FILE:boat_server>)
  set_tests_properties(compiled_selection_guard PROPERTIES LABELS "cpu;quick" TIMEOUT 60)
  if(CMAKE_NM AND NOT MSVC)
    # Negative control: a validator that links the fixtures must trip the executable check.
    add_test(NAME compiled_selection_guard_detects COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/tests/lint/check_compiled_selection.py
      --source-dir ${CMAKE_CURRENT_SOURCE_DIR} --nm ${CMAKE_NM}
      --binary $<TARGET_FILE:validate_boat_voyage>)
    set_tests_properties(compiled_selection_guard_detects PROPERTIES LABELS "cpu;quick" TIMEOUT 60
      PASS_REGULAR_EXPRESSION "contains boat_fixture_voyage_outer")
  endif()
endif()
set(BOAT_CORE_BOUNDARY_NM)
if(CMAKE_NM AND NOT MSVC)
  set(BOAT_CORE_BOUNDARY_NM --nm ${CMAKE_NM} --archive $<TARGET_FILE:proteus_boat_core>)
endif()
# No test may wait for wall-clock time to pass (docs/TESTING.md, "No wall time").
add_test(NAME test_time COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/lint/check_test_time.py --root ${CMAKE_CURRENT_SOURCE_DIR})
set_tests_properties(test_time PROPERTIES PASS_REGULAR_EXPRESSION "test_time=ok")
# AR3: browser bridges live in CMake-selected *_web.c backends; migrated files use their services.
add_test(NAME platform_bridges COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/lint/check_platform_bridges.py --root ${CMAKE_CURRENT_SOURCE_DIR})
set_tests_properties(platform_bridges PROPERTIES LABELS "cpu;quick"
  PASS_REGULAR_EXPRESSION "platform_bridges=ok")
add_test(NAME platform_bridges_detects COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/lint/check_platform_bridges.py --self-test)
set_tests_properties(platform_bridges_detects PROPERTIES LABELS "cpu;quick"
  PASS_REGULAR_EXPRESSION "platform_bridges_self_test=ok")
# AR4: common plugin staging holds no OS handles, process launch or JavaScript bridges.
add_test(NAME plugin_stage_backend COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/lint/check_plugin_stage_backend.py
  --root ${CMAKE_CURRENT_SOURCE_DIR})
set_tests_properties(plugin_stage_backend PROPERTIES PASS_REGULAR_EXPRESSION
  "plugin_stage_backend=ok")
add_test(NAME plugin_stage_backend_self_test COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/lint/check_plugin_stage_backend.py
  --root ${CMAKE_CURRENT_SOURCE_DIR} --self-test)
set_tests_properties(plugin_stage_backend_self_test PROPERTIES PASS_REGULAR_EXPRESSION
  "plugin_stage_backend self-test=ok")
# AR5: plugin data and its data-only consumers need no Lua, files, processes or bridges.
set(PLUGIN_DATA_BOUNDARY_NM)
if(CMAKE_NM AND NOT MSVC)
  set(PLUGIN_DATA_BOUNDARY_NM --nm ${CMAKE_NM} --archive $<TARGET_FILE:proteus_plugin_data>
    --archive $<TARGET_FILE:proteus_boat_core> --archive $<TARGET_FILE:proteus_json>
    --consumer-archive $<TARGET_FILE:proteus_sandbox_save>
    --consumer-archive $<TARGET_FILE:proteus_plugin_catalog>)
endif()
add_test(NAME plugin_data_boundary COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/lint/check_plugin_data_boundary.py
  --root ${CMAKE_CURRENT_SOURCE_DIR} ${PLUGIN_DATA_BOUNDARY_NM})
set_tests_properties(plugin_data_boundary PROPERTIES PASS_REGULAR_EXPRESSION
  "plugin_data_boundary=ok")
add_test(NAME plugin_data_boundary_self_test COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/lint/check_plugin_data_boundary.py
  --root ${CMAKE_CURRENT_SOURCE_DIR} --self-test)
set_tests_properties(plugin_data_boundary_self_test PROPERTIES PASS_REGULAR_EXPRESSION
  "plugin_data_boundary self-test=ok")
add_test(NAME boat_core_boundary COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/lint/check_core_boundary.py --root ${CMAKE_CURRENT_SOURCE_DIR}
  ${BOAT_CORE_BOUNDARY_NM} --module core)
set_tests_properties(boat_core_boundary PROPERTIES PASS_REGULAR_EXPRESSION "core_boundary=ok")
add_test(NAME boat_core_boundary_self_test COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/lint/check_core_boundary.py --self-test)
set_tests_properties(boat_core_boundary_self_test PROPERTIES LABELS "cpu;quick"
  PASS_REGULAR_EXPRESSION "self-test:.*violations rejected; clean source accepted")
# The net library (codec, sessions, memory transport) obeys the same rules, with no sockets.
set(BOAT_NET_BOUNDARY_NM)
if(CMAKE_NM AND NOT MSVC)
  set(BOAT_NET_BOUNDARY_NM --nm ${CMAKE_NM} --archive $<TARGET_FILE:proteus_boat_core>
    --archive $<TARGET_FILE:proteus_boat_net>)
endif()
add_test(NAME boat_net_boundary COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/lint/check_core_boundary.py --root ${CMAKE_CURRENT_SOURCE_DIR}
  ${BOAT_NET_BOUNDARY_NM} --module core --module net)
set_tests_properties(boat_net_boundary PROPERTIES PASS_REGULAR_EXPRESSION "core_boundary=ok")
# Neither boundary library may link Lua or the plugin host (docs/PLUGIN_PLAN.md).
foreach(target proteus_boat_core proteus_boat_net)
  get_target_property(links ${target} LINK_LIBRARIES)
  if(links MATCHES "proteus_lua|proteus_plugins")
    message(FATAL_ERROR "${target} must not link Lua or the plugin host")
  endif()
endforeach()

add_test(NAME module_includes COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/lint/check_module_includes.py --root ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME module_includes_self_test COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/lint/check_module_includes.py --self-test)
set_tests_properties(module_includes module_includes_self_test PROPERTIES LABELS "cpu;quick")

# H2: the checker's own logic runs everywhere on synthetic ELF files.
add_test(NAME binary_hardening_selftest COMMAND ${Python3_EXECUTABLE} -I
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/lint/check_binary_hardening.py --selftest)
set_tests_properties(binary_hardening_selftest PROPERTIES LABELS "cpu;quick" TIMEOUT 60
  PASS_REGULAR_EXPRESSION "selftest=ok")
if(PROTEUS_HARDENED)
  # The server binary built here must carry the flags; fortification needs optimization.
  set(BOAT_HARDEN_FORTIFY)
  if(NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(BOAT_HARDEN_FORTIFY --fortify)
  endif()
  add_test(NAME boat_server_hardening COMMAND ${Python3_EXECUTABLE} -I
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/lint/check_binary_hardening.py ${BOAT_HARDEN_FORTIFY}
    $<TARGET_FILE:boat_server>)
  set_tests_properties(boat_server_hardening PROPERTIES LABELS "cpu;quick" TIMEOUT 60
    PASS_REGULAR_EXPRESSION "boat_server: hardened")
endif()
# Marina M5 W5: a package's copy of a shared module equals plugins/_shared's, and plugins/_shared is
# never listed as a package (fix drift with tools/plugin_author.py sync-shared).
add_test(NAME plugin_shared COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/lint/check_plugin_shared.py --root ${CMAKE_CURRENT_SOURCE_DIR})
set_tests_properties(plugin_shared PROPERTIES LABELS "cpu;quick" PASS_REGULAR_EXPRESSION
  "plugin_shared=ok")
add_test(NAME plugin_shared_detects COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/lint/check_plugin_shared.py --self-test)
set_tests_properties(plugin_shared_detects PROPERTIES LABELS "cpu;quick" PASS_REGULAR_EXPRESSION
  "plugin_shared self-test=ok")

# RE2.5: raylib-free targets carry no direct or transitive raylib link dependency.
function(_proteus_json_escape input out_var)
  string(REPLACE "\\" "\\\\" escaped "${input}")
  string(REPLACE "\"" "\\\"" escaped "${escaped}")
  set(${out_var} "\"${escaped}\"" PARENT_SCOPE)
endfunction()

function(_proteus_json_list items out_var)
  set(joined "")
  foreach(item IN LISTS items)
    _proteus_json_escape("${item}" quoted)
    if(joined)
      string(APPEND joined ", ")
    endif()
    string(APPEND joined "${quoted}")
  endforeach()
  set(${out_var} "[${joined}]" PARENT_SCOPE)
endfunction()

set(PROTEUS_RAYLIB_FREE_TARGETS
  proteus_boat_core
  proteus_boat_net
  proteus_boat_scenery
  proteus_boat_deflate
  proteus_plugin_data
  proteus_plugins
  proteus_work_session
  proteus_file
  proteus_host_clock
  proteus_frame_pacer
  proteus_image
  proteus_bmfont
  proteus_scene
  proteus_boat_session
  proteus_boat_drive
  proteus_local_drive
  proteus_wake_objective
  proteus_host_input
  proteus_sdl_shell
  proteus_sdl_audio
  proteus_boat_audio
  proteus_music_runtime
  proteus_gpu_sdl
  boat_server
  boat_bot
  water_atlas_bake
  ambient_bake
  boat_race_trial
  harbor_review
  boat_banking_review
  boat_flag_review
  boat_fleet_review
  wake_velocity
  boat_plugin_worker
)
set(_rlf_queue ${PROTEUS_RAYLIB_FREE_TARGETS})
set(_rlf_visited)
set(_rlf_json_entries)
while(_rlf_queue)
  list(POP_FRONT _rlf_queue _rlf_tgt)
  if(_rlf_tgt IN_LIST _rlf_visited OR NOT TARGET "${_rlf_tgt}")
    continue()
  endif()
  list(APPEND _rlf_visited "${_rlf_tgt}")
  get_target_property(_rlf_type "${_rlf_tgt}" TYPE)
  get_target_property(_rlf_imported "${_rlf_tgt}" IMPORTED)
  set(_rlf_ll)
  if(NOT _rlf_type STREQUAL "INTERFACE_LIBRARY")
    get_target_property(_rlf_ll "${_rlf_tgt}" LINK_LIBRARIES)
    if(NOT _rlf_ll)
      set(_rlf_ll)
    endif()
  endif()
  get_target_property(_rlf_ill "${_rlf_tgt}" INTERFACE_LINK_LIBRARIES)
  if(NOT _rlf_ill)
    set(_rlf_ill)
  endif()
  set(_rlf_inc)
  if(NOT _rlf_type STREQUAL "INTERFACE_LIBRARY")
    get_target_property(_rlf_raw_inc "${_rlf_tgt}" INCLUDE_DIRECTORIES)
    if(_rlf_raw_inc)
      list(APPEND _rlf_inc ${_rlf_raw_inc})
    endif()
  endif()
  get_target_property(_rlf_iinc "${_rlf_tgt}" INTERFACE_INCLUDE_DIRECTORIES)
  if(_rlf_iinc)
    list(APPEND _rlf_inc ${_rlf_iinc})
  endif()
  set(_rlf_srcs)
  if(NOT _rlf_imported AND NOT _rlf_type STREQUAL "INTERFACE_LIBRARY")
    get_target_property(_rlf_raw_srcs "${_rlf_tgt}" SOURCES)
    get_target_property(_rlf_sdir "${_rlf_tgt}" SOURCE_DIR)
    if(_rlf_raw_srcs)
      foreach(_rlf_s IN LISTS _rlf_raw_srcs)
        if(_rlf_s MATCHES "\\$<")
          continue()
        endif()
        if(NOT IS_ABSOLUTE "${_rlf_s}" AND _rlf_sdir)
          list(APPEND _rlf_srcs "${_rlf_sdir}/${_rlf_s}")
        else()
          list(APPEND _rlf_srcs "${_rlf_s}")
        endif()
      endforeach()
    endif()
  endif()

  set(_rlf_tokens "${_rlf_ll};${_rlf_ill}")
  string(REPLACE "$<" ";" _rlf_tokens "${_rlf_tokens}")
  string(REPLACE ">" ";" _rlf_tokens "${_rlf_tokens}")
  string(REPLACE "," ";" _rlf_tokens "${_rlf_tokens}")
  string(REGEX REPLACE "([^:]):([^:])" "\\1;\\2" _rlf_tokens "${_rlf_tokens}")
  string(REGEX REPLACE "^:([^:])" ";\\1" _rlf_tokens "${_rlf_tokens}")
  foreach(_rlf_tok IN LISTS _rlf_tokens)
    if(TARGET "${_rlf_tok}" AND NOT _rlf_tok IN_LIST _rlf_visited)
      list(APPEND _rlf_queue "${_rlf_tok}")
    endif()
  endforeach()

  _proteus_json_escape("${_rlf_tgt}" _rlf_key_json)
  _proteus_json_escape("${_rlf_type}" _rlf_type_json)
  _proteus_json_list("${_rlf_ll}" _rlf_ll_json)
  _proteus_json_list("${_rlf_ill}" _rlf_ill_json)
  _proteus_json_list("${_rlf_inc}" _rlf_inc_json)
  _proteus_json_list("${_rlf_srcs}" _rlf_srcs_json)
  set(_rlf_entry
    "    ${_rlf_key_json}: {\"type\": ${_rlf_type_json}, \"link_libraries\": ${_rlf_ll_json}, \"interface_link_libraries\": ${_rlf_ill_json}, \"include_directories\": ${_rlf_inc_json}, \"sources\": ${_rlf_srcs_json}}")
  if(_rlf_json_entries)
    string(APPEND _rlf_json_entries ",\n")
  endif()
  string(APPEND _rlf_json_entries "${_rlf_entry}")
endwhile()

file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/raylib_free_targets_manifest.json"
  "{\n  \"targets\": {\n${_rlf_json_entries}\n  }\n}\n")

set(_rlf_artifact_entries)
foreach(_rlf_tgt IN LISTS PROTEUS_RAYLIB_FREE_TARGETS)
  if(TARGET "${_rlf_tgt}")
    _proteus_json_escape("${_rlf_tgt}" _rlf_key_json)
    set(_rlf_art_entry "  ${_rlf_key_json}: \"$<TARGET_FILE:${_rlf_tgt}>\"")
    if(_rlf_artifact_entries)
      string(APPEND _rlf_artifact_entries ",\n")
    endif()
    string(APPEND _rlf_artifact_entries "${_rlf_art_entry}")
  endif()
endforeach()
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/raylib_free_targets_artifacts_$<CONFIG>.json"
  CONTENT "{\n${_rlf_artifact_entries}\n}\n")

set(_rlf_nm_arg)
if(CMAKE_NM AND NOT MSVC)
  set(_rlf_nm_arg --nm ${CMAKE_NM})
endif()
add_test(NAME raylib_free_targets COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/lint/check_raylib_free_targets.py
  --root ${CMAKE_CURRENT_SOURCE_DIR}
  --manifest ${CMAKE_CURRENT_BINARY_DIR}/raylib_free_targets_manifest.json
  --artifacts ${CMAKE_CURRENT_BINARY_DIR}/raylib_free_targets_artifacts_$<CONFIG>.json
  ${_rlf_nm_arg})
set_tests_properties(raylib_free_targets PROPERTIES LABELS "cpu;quick;ci"
  PASS_REGULAR_EXPRESSION "raylib_free_targets=ok")
add_test(NAME raylib_free_targets_self_test COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/lint/check_raylib_free_targets.py --self-test)
set_tests_properties(raylib_free_targets_self_test PROPERTIES LABELS "cpu;quick;ci"
  PASS_REGULAR_EXPRESSION "raylib_free_targets self-test=ok")
