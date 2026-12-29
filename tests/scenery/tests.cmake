# tests/scenery: registered from tests/tests.cmake in the project root's directory scope.

# Adventure A1.1: explicit map descriptions and independently owned collision caches.
add_executable(validate_boat_map tests/scenery/validate_boat_map.c)
target_link_libraries(validate_boat_map PRIVATE proteus_boat_scenery proteus_file)
target_compile_options(validate_boat_map PRIVATE ${PROTEUS_WARNINGS})
proteus_add_case_tests(boat_map validate_boat_map LABELS core cpu)
# Adventure A3.1: the baked first outer-river slice answers the A0.3 route and shelter queries.
add_executable(validate_boat_outer_map tests/scenery/validate_boat_outer_map.c)
target_link_libraries(validate_boat_outer_map PRIVATE proteus_boat_scenery proteus_file)
target_compile_options(validate_boat_outer_map PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME boat_outer_map COMMAND validate_boat_outer_map)
set_tests_properties(boat_outer_map PROPERTIES PASS_REGULAR_EXPRESSION "boat_outer_map=ok")
# Solo minimap: baked chart, projection, markers and trim; --screenshot writes review captures.
# Adventure A3.5i: scenery packs load once, match the compiled water and reject bad input.
add_executable(validate_boat_scenery tests/scenery/validate_boat_scenery.c)
target_link_libraries(validate_boat_scenery PRIVATE proteus_scene proteus_file proteus_boat_deflate)
target_compile_options(validate_boat_scenery PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME boat_scenery COMMAND validate_boat_scenery)
set_tests_properties(boat_scenery PROPERTIES PASS_REGULAR_EXPRESSION "boat_scenery=ok")
# Adventure A2.2: in-memory tile catalogue and indexed collision, exact against the full scan.
add_executable(validate_boat_map_index tests/scenery/validate_boat_map_index.c)
target_link_libraries(validate_boat_map_index PRIVATE proteus_boat_scenery proteus_file)
target_compile_options(validate_boat_map_index PRIVATE ${PROTEUS_WARNINGS})
proteus_add_case_tests(boat_map_index validate_boat_map_index LABELS core cpu)
# Buildings: the window generator's seeds and expansion of the shipped packs' facade records.
add_executable(validate_building_windows tests/scenery/validate_building_windows.c)
target_link_libraries(validate_building_windows PRIVATE proteus_boat_scenery proteus_file)
target_compile_options(validate_building_windows PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME building_windows COMMAND validate_building_windows)
set_tests_properties(building_windows PROPERTIES PASS_REGULAR_EXPRESSION "building_windows=ok"
  LABELS "core;cpu")

# Procedural P2: actual C shoreline clearance on the generated routes, independent life and pack.
add_executable(validate_boat_archipelago tests/scenery/validate_boat_archipelago.c)
target_link_libraries(validate_boat_archipelago PRIVATE proteus_scene)
target_compile_options(validate_boat_archipelago PRIVATE ${PROTEUS_WARNINGS})
# The shipped bake's validator; a pilot build (PROTEUS_ARCHIPELAGO_BAKE_DIR) has boat_archipelago_pilot.
if(NOT PROTEUS_ARCHIPELAGO_BAKE_DIR)
  add_test(NAME boat_archipelago COMMAND validate_boat_archipelago)
  set_tests_properties(boat_archipelago PROPERTIES LABELS "core;cpu"
    PASS_REGULAR_EXPRESSION "boat_archipelago=ok")
endif()

# G5d: load, play and leave run-time worlds at reused addresses; release refusal and slots.
add_executable(validate_boat_world_lifetime tests/scenery/validate_boat_world_lifetime.c)
target_link_libraries(validate_boat_world_lifetime PRIVATE proteus_scene proteus_boat_session
  proteus_boat_deflate)
target_compile_options(validate_boat_world_lifetime PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME boat_world_lifetime COMMAND validate_boat_world_lifetime)
set_tests_properties(boat_world_lifetime PROPERTIES LABELS "cpu"
  PASS_REGULAR_EXPRESSION "boat_world_lifetime=ok")

# G5g: CPU drawing, GPU source data, collision and the life scene agree on the compiled world; a
# run-time copy is damaged one thing at a time. Its pack is the shipped one, or the pilot bake's.
add_executable(validate_boat_world_agreement tests/scenery/validate_boat_world_agreement.c)
target_link_libraries(validate_boat_world_agreement PRIVATE proteus_scene)
target_compile_options(validate_boat_world_agreement PRIVATE ${PROTEUS_WARNINGS})
if(PROTEUS_ARCHIPELAGO_BAKE_DIR)
  get_filename_component(PROTEUS_ARCHIPELAGO_PACK_DIR "${PROTEUS_ARCHIPELAGO_BAKE_DIR}" ABSOLUTE
    BASE_DIR "${PROJECT_SOURCE_DIR}")
  target_compile_definitions(validate_boat_world_agreement PRIVATE
    PROTEUS_ARCHIPELAGO_PACK="${PROTEUS_ARCHIPELAGO_PACK_DIR}/scenery.bin")
else()
  target_compile_definitions(validate_boat_world_agreement PRIVATE
    PROTEUS_ARCHIPELAGO_PACK="${PROJECT_SOURCE_DIR}/assets/geometry/archipelago/scenery.bin")
endif()
add_test(NAME boat_world_agreement COMMAND validate_boat_world_agreement)
set_tests_properties(boat_world_agreement PROPERTIES LABELS "core;cpu"
  PASS_REGULAR_EXPRESSION "boat_world_agreement=ok")

# G5h2: the world pack loader over the packs of tests/tools/world_pack_fixtures.py. The mutations
# list (Python's verdict on seeded damage) and the byte-by-byte sweeps are slow.
add_executable(validate_boat_world_pack tests/scenery/validate_boat_world_pack.c)
target_link_libraries(validate_boat_world_pack PRIVATE proteus_scene proteus_boat_session
  proteus_boat_deflate)
target_compile_options(validate_boat_world_pack PRIVATE ${PROTEUS_WARNINGS})
if(Python3_FOUND)
  set(PROTEUS_WORLD_PACKS "${CMAKE_CURRENT_BINARY_DIR}/world-pack-fixtures")
  set(PROTEUS_WORLD_PACK_TOOL ${Python3_EXECUTABLE}
    ${PROJECT_SOURCE_DIR}/tests/tools/world_pack_fixtures.py ${PROTEUS_WORLD_PACKS})
  add_test(NAME boat_world_pack_fixtures COMMAND ${PROTEUS_WORLD_PACK_TOOL})
  add_test(NAME boat_world_pack_mutations COMMAND ${PROTEUS_WORLD_PACK_TOOL} --mutations 4000)
  set_tests_properties(boat_world_pack_fixtures PROPERTIES FIXTURES_SETUP world_packs TIMEOUT 60)
  set_tests_properties(boat_world_pack_mutations PROPERTIES FIXTURES_SETUP world_pack_mutations
    TIMEOUT 120)
  foreach(case primitives contents renamed verdicts saltvik saltvik_routes loads files truncation flips extremes sealed_flips
      random_damage mutations lifetime budget_stops budget)
    add_test(NAME boat_world_pack.${case}
      COMMAND validate_boat_world_pack ${PROTEUS_WORLD_PACKS} --case ${case})
    set_tests_properties(boat_world_pack.${case} PROPERTIES FIXTURES_REQUIRED world_packs
      TIMEOUT 300 PASS_REGULAR_EXPRESSION "boat_world_pack=ok")
  endforeach()
  set_tests_properties(boat_world_pack.mutations PROPERTIES
    FIXTURES_REQUIRED "world_packs;world_pack_mutations")
  add_test(NAME boat_world_pack_budget_fixtures COMMAND ${PROTEUS_WORLD_PACK_TOOL} --budget)
  set_tests_properties(boat_world_pack_budget_fixtures PROPERTIES
    FIXTURES_SETUP world_pack_budget TIMEOUT 120)
  set_tests_properties(boat_world_pack.budget PROPERTIES FIXTURES_REQUIRED world_pack_budget)
endif()

# G1b-3: only a build configured with PROTEUS_ARCHIPELAGO_BAKE_DIR holds the pilot's voyages.
if(PROTEUS_ARCHIPELAGO_BAKE_DIR)
  add_executable(validate_boat_archipelago_pilot tests/scenery/validate_boat_archipelago_pilot.c)
  target_link_libraries(validate_boat_archipelago_pilot PRIVATE proteus_scene)
  target_compile_options(validate_boat_archipelago_pilot PRIVATE ${PROTEUS_WARNINGS})
  add_test(NAME boat_archipelago_pilot COMMAND validate_boat_archipelago_pilot)
  set_tests_properties(boat_archipelago_pilot PROPERTIES LABELS "core;cpu"
    PASS_REGULAR_EXPRESSION "boat_archipelago_pilot=ok")
endif()
# The route search that the bake and the game share.
add_executable(validate_boat_route_search tests/scenery/validate_boat_route_search.c)
target_link_libraries(validate_boat_route_search PRIVATE proteus_boat_scenery)
target_compile_options(validate_boat_route_search PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME boat_route_search COMMAND validate_boat_route_search)
set_tests_properties(boat_route_search PROPERTIES LABELS "core;cpu;quick")
add_test(NAME boat_route_search_world COMMAND validate_boat_route_search
  ${PROJECT_SOURCE_DIR}/assets/worlds/lofoten/world.pack)
set_tests_properties(boat_route_search_world PROPERTIES LABELS "core;cpu")
