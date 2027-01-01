# Boating code links from static libraries, once per executable, without cycles:
# core <- render <- gpu, and render <- session <- drive.
# Core: clock, physics, pose, locations/world/shoreline, water queries, wakes, course crossing,
# harbor/traffic contacts and boat/city geometry data. It must not draw, read input, open
# windows or audio, or touch files; boat_core_boundary checks its sources and symbols.
set(PROTEUS_BOAT_CORE_SOURCES
  boat_archipelago.c boat_archipelago.h
  boat_cargo.c boat_cargo.h
  boat_cast.c boat_cast.h boat_convoy.c boat_convoy.h boat_hour.c boat_hour.h
  boat_rocked.c boat_rocked.h
  boat_explored.c boat_explored.h boat_pilot.c boat_pilot.h
  boat_radio.c boat_radio.h
  boat_generated_world.c boat_generated_world.h
  boat_vessel_wake.c boat_vessel_wake.h
  boat.c boat.h boat_clock.h boat_course.c boat_course.h
  boat_combat.c boat_combat.h boat_fleet.c boat_fleet.h boat_match.c boat_match.h boat_race.c boat_race.h boat_location.c boat_location.h boat_map.c
  boat_map.h boat_map_tiles.c boat_map_tiles.h
  boat_model.c boat_model.h boat_pose.c boat_pose.h
  boat_quay.c boat_quay.h
  boat_room_definition.c boat_room_definition.h
  boat_route_clearance.c boat_route_clearance.h
  boat_route_leg.c boat_route_leg.h
  boat_route_arc.c boat_route_arc.h
  boat_route_path.c boat_route_path.h
  boat_route_harbour.c boat_route_harbour.h boat_route_math.h
  boat_route_round.c boat_route_round.h
  boat_route_search.c boat_route_search.h
  boat_route_voyage.c boat_route_voyage.h
  boat_schedule.c boat_schedule.h
  boat_text.h
  boat_service.c boat_service.h
  boat_scene_definition.c boat_scene_definition.h
  boat_marks.c boat_marks.h
  waterfront_flock.c waterfront_flock.h
  boat_input.h boat_helm.h boat_reset_hold.h boat_throttle.h boat_steering.h boat_view_state.h boat_wake_objects.c
  boat_wake_objects.h boat_wake_crowd.c boat_wake_crowd.h boat_water.c boat_coast.c boat_coast.h
  boat_voyage.c boat_voyage.h boat_water.h boat_work.h boat_world.c boat_world.h
  boat_math.h boat_types.h geometry3d.h
  saltvik.c saltvik.h
  waterfront_city.c waterfront_city.h waterfront_harbor.c waterfront_harbor.h
  waterfront_outer.c waterfront_outer.h
  waterfront_route.c waterfront_route.h
  waterfront_service.c waterfront_service.h
  waterfront_traffic.c waterfront_traffic.h
  waterfront_upstream.c waterfront_upstream.h)
add_library(proteus_boat_core STATIC ${PROTEUS_BOAT_CORE_SOURCES})
target_include_directories(proteus_boat_core PUBLIC ${PROJECT_SOURCE_DIR}/src)
if(NOT MSVC AND NOT APPLE)
  target_link_libraries(proteus_boat_core PUBLIC m)
endif()
target_compile_options(proteus_boat_core PRIVATE ${PROTEUS_WARNINGS})
if(PROTEUS_ARCHIPELAGO_BAKE_DIR)
  get_filename_component(PROTEUS_ARCHIPELAGO_BAKE_ABS "${PROTEUS_ARCHIPELAGO_BAKE_DIR}" ABSOLUTE
    BASE_DIR "${PROJECT_SOURCE_DIR}")
  foreach(header life.h places.h water.h)
    if(NOT EXISTS "${PROTEUS_ARCHIPELAGO_BAKE_ABS}/${header}")
      message(FATAL_ERROR "PROTEUS_ARCHIPELAGO_BAKE_DIR lacks ${header}: ${PROTEUS_ARCHIPELAGO_BAKE_ABS}")
    endif()
    file(WRITE "${CMAKE_BINARY_DIR}/archipelago_bake/archipelago_bake/${header}"
      "#include \"${PROTEUS_ARCHIPELAGO_BAKE_ABS}/${header}\"\n")
  endforeach()
  target_include_directories(proteus_boat_core PRIVATE "${CMAKE_BINARY_DIR}/archipelago_bake")
  target_compile_definitions(proteus_boat_core PRIVATE PROTEUS_ARCHIPELAGO_BAKE=1)
  set_property(SOURCE boat_archipelago.c APPEND PROPERTY OBJECT_DEPENDS
    "${PROTEUS_ARCHIPELAGO_BAKE_ABS}/life.h" "${PROTEUS_ARCHIPELAGO_BAKE_ABS}/places.h"
    "${PROTEUS_ARCHIPELAGO_BAKE_ABS}/water.h")
endif()
