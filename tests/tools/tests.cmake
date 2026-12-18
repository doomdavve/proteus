# tests/tools: registered from tests/tests.cmake in the project root's directory scope.

add_test(NAME archipelago_generator COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/tools/test_generate_archipelago.py)
set_tests_properties(archipelago_generator PROPERTIES LABELS "cpu;slow" TIMEOUT 180)
add_test(NAME coast_atlas COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/tools/test_coast_atlas.py)
set_tests_properties(coast_atlas PROPERTIES LABELS "cpu;slow" TIMEOUT 180)
add_test(NAME coast_navigation COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/tools/test_coast_navigation.py)
set_tests_properties(coast_navigation PROPERTIES LABELS "cpu;slow" TIMEOUT 180)
add_test(NAME archipelago_exact COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/tools/test_archipelago_exact.py)
set_tests_properties(archipelago_exact PROPERTIES LABELS "cpu;slow" TIMEOUT 120)
add_test(NAME archipelago_sites COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/tools/test_archipelago_sites.py)
set_tests_properties(archipelago_sites PROPERTIES LABELS "cpu;slow" TIMEOUT 60)
add_test(NAME archipelago_fleet COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/tools/test_archipelago_fleet.py)
set_tests_properties(archipelago_fleet PROPERTIES LABELS "cpu;quick" TIMEOUT 30)
add_test(NAME world_recipe COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/tools/test_world_recipe.py)
set_tests_properties(world_recipe PROPERTIES LABELS "cpu;quick" TIMEOUT 30)
add_test(NAME native_terrain COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/tools/test_native_terrain.py $<TARGET_FILE:terrain_bake>
  $<TARGET_FILE:validate_terrain_mesh> NativeTerrain)
set_tests_properties(native_terrain PROPERTIES LABELS "cpu;slow;worldgen" TIMEOUT 120)
add_test(NAME lofoten_bake COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/tools/test_native_terrain.py $<TARGET_FILE:terrain_bake>
  $<TARGET_FILE:validate_terrain_mesh> LofotenBake)
set_tests_properties(lofoten_bake PROPERTIES LABELS "cpu;slow;worldgen" TIMEOUT 900)
add_test(NAME bake_diagnostics COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/tools/test_bake_diagnostics.py)
set_tests_properties(bake_diagnostics PROPERTIES LABELS "cpu;quick" TIMEOUT 30)
add_test(NAME world_pack COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/tools/test_world_pack.py)
set_tests_properties(world_pack PROPERTIES LABELS "cpu;quick" TIMEOUT 30)
add_test(NAME world_registry COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/tools/test_world_registry.py)
set_tests_properties(world_registry PROPERTIES LABELS "cpu;slow" TIMEOUT 30)
add_test(NAME archipelago_atlas_bake COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/tools/test_archipelago_atlas_bake.py)
set_tests_properties(archipelago_atlas_bake PROPERTIES LABELS "cpu;slow" TIMEOUT 700)
add_test(NAME archipelago_shipped COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/tools/test_archipelago_atlas_bake.py ShippedBake)
set_tests_properties(archipelago_shipped PROPERTIES LABELS "cpu;quick" TIMEOUT 30)
# Minutes of baking that only generator changes can break: outside `ctest --preset full`.
foreach(test archipelago_generator coast_atlas coast_navigation archipelago_exact archipelago_atlas_bake)
  set_property(TEST ${test} APPEND PROPERTY LABELS worldgen)
endforeach()

if(NOT EMSCRIPTEN)
  add_test(NAME boat_combat_lighting_hour_invalid
    COMMAND boat_combat_review --lighting-hour nope)
  add_test(NAME boat_combat_lighting_hour_missing
    COMMAND boat_combat_review --lighting-hour)
  set_tests_properties(boat_combat_lighting_hour_invalid boat_combat_lighting_hour_missing
    PROPERTIES WILL_FAIL TRUE LABELS "cpu;quick")
endif()
add_test(NAME boat_race_plugin_preview COMMAND boat_race_trial
  --plugin plugins/river-sprint --renderer cpu --output ${CMAKE_CURRENT_BINARY_DIR}/race-plugin.png --time 3)
set_tests_properties(boat_race_plugin_preview PROPERTIES
  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} LABELS "cpu;render;slow")
add_test(NAME boat_race_plugin_voyage_rejected COMMAND boat_race_trial
  --plugin plugins/langedrag --renderer cpu --output ${CMAKE_CURRENT_BINARY_DIR}/race-invalid.png)
set_tests_properties(boat_race_plugin_voyage_rejected PROPERTIES WILL_FAIL TRUE
  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} LABELS "cpu;quick")
add_test(NAME boat_race_trial COMMAND boat_race_trial --check)
set_tests_properties(boat_race_trial PROPERTIES
  PASS_REGULAR_EXPRESSION "boat_race_trial=ok" LABELS "core;cpu")
set_tests_properties(boat_race_trial PROPERTIES WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
if(PROTEUS_GPU_TESTS)
  add_test(NAME boat_race_trial_gpu COMMAND boat_race_trial --gpu-check)
  set_tests_properties(boat_race_trial_gpu PROPERTIES LABELS "gpu;render" RESOURCE_LOCK gpu
    PASS_REGULAR_EXPRESSION "ferry_visibility=ok" WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
endif()
add_test(NAME release_command COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/tools/test_cut_release.py)
set_tests_properties(release_command PROPERTIES LABELS "cpu")
add_test(NAME web_endpoint_configuration COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/tools/test_configure_web_endpoint.py)
add_test(NAME performance_analyzer COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/tools/test_compare_performance_reports.py)
set_tests_properties(performance_analyzer PROPERTIES LABELS "cpu")
set_tests_properties(web_endpoint_configuration PROPERTIES LABELS "cpu")
add_test(NAME worktree_gc COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/tools/test_worktree_gc.py)
set_tests_properties(worktree_gc PROPERTIES LABELS "cpu;quick")
add_test(NAME boat_benchmark_contract COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/tools/validate_boat_benchmark.py $<TARGET_FILE:boat_benchmark>)

add_executable(wake_objects_review tools/wake_objects_review.c)
target_include_directories(wake_objects_review PRIVATE ${raylib_SOURCE_DIR}/src)
target_link_libraries(wake_objects_review PRIVATE proteus_boat_session proteus_gpu)
target_compile_options(wake_objects_review PRIVATE
  $<$<C_COMPILER_ID:AppleClang,Clang,GNU>:-Wall;-Wextra;-Wpedantic>)
add_dependencies(wake_objects_review proteus_assets)
proteus_add_case_tests(wake_objects wake_objects_review LABELS cpu
  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
if(PROTEUS_GPU_TESTS)
  add_test(NAME wake_objects_gpu COMMAND wake_objects_review --gpu)
  set_tests_properties(wake_objects_gpu PROPERTIES WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    LABELS "gpu" RESOURCE_LOCK gpu TIMEOUT 120)
endif()
add_test(NAME boat_fleet_render COMMAND boat_fleet_review --check)
set_tests_properties(boat_fleet_render PROPERTIES LABELS "render;cpu"
  PASS_REGULAR_EXPRESSION "boat_fleet_render=ok")
add_test(NAME boat_plugin_catalog_invalid COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/tools/test_plugin_catalog_gen.py
  --generator $<TARGET_FILE:boat_plugin_catalog_gen>)
set_tests_properties(boat_plugin_catalog_invalid PROPERTIES LABELS "cpu" TIMEOUT 120)
add_test(NAME map_pack COMMAND ${Python3_EXECUTABLE} -I
  ${CMAKE_CURRENT_SOURCE_DIR}/tools/map_pack.py --self-test)
set_tests_properties(map_pack PROPERTIES PASS_REGULAR_EXPRESSION "map pack fixtures OK")
add_test(NAME building_packs COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/tools/check_building_packs.py)
set_tests_properties(building_packs PROPERTIES PASS_REGULAR_EXPRESSION "building_packs=ok"
  ENVIRONMENT PYTHONPATH=${CMAKE_CURRENT_SOURCE_DIR}/tools LABELS "cpu;quick")
add_test(NAME building_report COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tools/building_report.py --check)
set_tests_properties(building_report PROPERTIES
  PASS_REGULAR_EXPRESSION "overrides naming no baked building: none" LABELS "cpu;quick")
# The shared building kit needs the offline bake tooling (docs/adventure/requirements.txt).
execute_process(COMMAND ${Python3_EXECUTABLE} -c "import shapely, numpy, pyproj"
  RESULT_VARIABLE PROTEUS_BAKE_TOOLS OUTPUT_QUIET ERROR_QUIET)
if(PROTEUS_BAKE_TOOLS EQUAL 0)
  add_test(NAME building_kit COMMAND ${Python3_EXECUTABLE}
    ${CMAKE_CURRENT_SOURCE_DIR}/tools/building_kit.py)
  set_tests_properties(building_kit PROPERTIES PASS_REGULAR_EXPRESSION "building kit fixtures OK")
  add_test(NAME building_families COMMAND ${Python3_EXECUTABLE}
    ${CMAKE_CURRENT_SOURCE_DIR}/tools/building_families.py)
  set_tests_properties(building_families PROPERTIES
    PASS_REGULAR_EXPRESSION "building families OK")
endif()
foreach(map river outer)
  add_test(NAME water_atlas_${map} COMMAND water_atlas_bake --map ${map}
    --check ${CMAKE_CURRENT_SOURCE_DIR}/assets/geometry/${map}/water_atlas.bin)
  set_tests_properties(water_atlas_${map} PROPERTIES PASS_REGULAR_EXPRESSION "water_atlas=ok")
endforeach()
# Themed worlds TW4a-4: a registered world's atlas sidecar rebakes byte for byte from its pack.
add_test(NAME water_atlas_lofoten COMMAND water_atlas_bake
  --pack ${CMAKE_CURRENT_SOURCE_DIR}/assets/worlds/lofoten/world.pack
  --check ${CMAKE_CURRENT_SOURCE_DIR}/assets/worlds/lofoten/water_atlas.bin)
set_tests_properties(water_atlas_lofoten PROPERTIES PASS_REGULAR_EXPRESSION "water_atlas=ok")
foreach(map river outer)
  add_test(NAME ambient_${map} COMMAND ambient_bake --map ${map}
    --check ${CMAKE_CURRENT_SOURCE_DIR}/assets/geometry/${map}/ambient.bin)
  set_tests_properties(ambient_${map} PROPERTIES PASS_REGULAR_EXPRESSION "ambient=ok")
endforeach()
add_test(NAME boat_banking_presentation COMMAND boat_banking_review)
add_test(NAME boat_flag_cpu COMMAND boat_flag_review --scenario cruise --time 5
  --screenshot ${CMAKE_CURRENT_BINARY_DIR}/boat-flag-cpu.png)
set_tests_properties(boat_flag_cpu PROPERTIES WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME boat_river_route COMMAND boat_water_review --check)
add_test(NAME boat_river_wave_route COMMAND boat_water_review --check --waves)
add_test(NAME boat_outer_route COMMAND boat_water_review --check --scenario outer --waves)
add_test(NAME ferry_cpu_screenshot COMMAND harbor_review --renderer cpu --view ferry
  --time 40 --screenshot ${CMAKE_CURRENT_BINARY_DIR}/ferry-cpu.png)
add_test(NAME harbor_cpu_screenshot COMMAND harbor_review --renderer cpu --view marina
  --screenshot ${CMAKE_CURRENT_BINARY_DIR}/harbor-marina-cpu.png)

# R0 is an opt-in measurement tool: never gate tests on elapsed timing.
add_executable(wake_research tools/wake_research.c)
target_include_directories(wake_research PRIVATE ${raylib_SOURCE_DIR}/src)
target_link_libraries(wake_research PRIVATE proteus_boat_session proteus_gpu proteus_plugins)
target_compile_options(wake_research PRIVATE ${PROTEUS_WARNINGS})
add_dependencies(wake_research proteus_assets)
add_test(NAME wake_research_contract COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/tools/test_wake_research.py $<TARGET_FILE:wake_research>
  $<TARGET_FILE:wake_turn_probes>)
set_tests_properties(wake_research_contract PROPERTIES LABELS "cpu;slow"
  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
add_executable(wake_coverage tools/wake_coverage.c)
target_link_libraries(wake_coverage PRIVATE proteus_plugins)
target_compile_options(wake_coverage PRIVATE ${PROTEUS_WARNINGS})
add_executable(wake_encounters tools/wake_encounters.c)
target_link_libraries(wake_encounters PRIVATE proteus_boat_session)
target_compile_options(wake_encounters PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME wake_research_encounters COMMAND wake_encounters
  ${CMAKE_CURRENT_BINARY_DIR}/wake-research-encounters)
set_tests_properties(wake_research_encounters PROPERTIES LABELS "cpu;core;slow")
add_executable(wake_turn_probes tools/wake_turn_probes.c)
target_link_libraries(wake_turn_probes PRIVATE proteus_boat_core)
target_compile_options(wake_turn_probes PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME wake_research_coverage COMMAND wake_coverage
  ${CMAKE_CURRENT_SOURCE_DIR}/plugins/marina-berth-demo
  ${CMAKE_CURRENT_BINARY_DIR}/wake-research-coverage.csv)
set_tests_properties(wake_research_coverage PROPERTIES LABELS "cpu;slow"
  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})

add_test(NAME wake_research_scene COMMAND wake_research
  --output ${CMAKE_CURRENT_BINARY_DIR}/wake-research-scene --location outer
  --scene plugins/marina-berth-demo --check-scene)
set_tests_properties(wake_research_scene PROPERTIES LABELS "cpu;render;slow"
  PASS_REGULAR_EXPRESSION "wake_research_scene=ok"
  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})

# Isolated R2a field screen: deliberately not linked into a production target.
add_executable(wake_geometry tools/wake_geometry.c tools/wake_geometry_review.c)
# Temporary raylib link for ExportImage in wake_geometry_review.c until RE2.4.
target_link_libraries(wake_geometry PRIVATE proteus_boat_core raylib)
target_compile_options(wake_geometry PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME wake_geometry_contract COMMAND wake_geometry --check)
set_tests_properties(wake_geometry_contract PROPERTIES LABELS "cpu;slow")

add_executable(wake_capture tools/wake_geometry.c tools/wake_capture.c tools/wake_capture_review.c)
target_link_libraries(wake_capture PRIVATE proteus_boat_core)
target_compile_options(wake_capture PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME wake_capture_contract COMMAND wake_capture)
set_tests_properties(wake_capture_contract PROPERTIES LABELS "cpu;slow")

add_executable(wake_transport tools/wake_geometry.c tools/wake_capture.c
    tools/wake_transport.c tools/wake_transport_review.c)
# Temporary raylib link for ExportImage in wake_transport_review.c until RE2.4.
target_link_libraries(wake_transport PRIVATE proteus_boat_core raylib)
target_compile_options(wake_transport PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME wake_transport_contract COMMAND wake_transport --check)
set_tests_properties(wake_transport_contract PROPERTIES LABELS "cpu;slow")

add_executable(wake_transport_basin tools/wake_geometry.c tools/wake_capture.c
    tools/wake_transport.c tools/wake_transport_basin.c)
target_link_libraries(wake_transport_basin PRIVATE proteus_boat_session proteus_gpu)
target_compile_options(wake_transport_basin PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME wake_transport_basin_contract COMMAND wake_transport_basin --check)
set_tests_properties(wake_transport_basin_contract PROPERTIES LABELS "cpu;render;slow"
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME wake_transport_basin_gpu_rejected COMMAND ${Python3_EXECUTABLE}
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/tools/test_wake_transport_basin.py
    $<TARGET_FILE:wake_transport_basin>)
set_tests_properties(wake_transport_basin_gpu_rejected PROPERTIES LABELS "cpu;quick")
