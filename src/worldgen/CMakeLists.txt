set(range_data "${CMAKE_CURRENT_BINARY_DIR}/generated/worldgen/lofoten_range.h")
set(tools "${PROJECT_SOURCE_DIR}/tools")
add_custom_command(OUTPUT "${range_data}"
  COMMAND "${Python3_EXECUTABLE}" "${tools}/compile_terrain_range.py"
          "${tools}/recipes/lofoten.json" "${range_data}"
  DEPENDS "${tools}/compile_terrain_range.py" "${tools}/world_recipe.py" "${tools}/recipes/lofoten.json"
  VERBATIM)

set(style_data "${CMAKE_CURRENT_BINARY_DIR}/generated/worldgen/lofoten_style.h")
add_custom_command(OUTPUT "${style_data}"
  COMMAND "${Python3_EXECUTABLE}" "${tools}/compile_world_style.py"
          "${tools}/recipes/lofoten-style.json" "${style_data}"
  DEPENDS "${tools}/compile_world_style.py" "${tools}/world_recipe.py" "${tools}/recipes/lofoten-style.json"
  VERBATIM)

add_library(proteus_worldgen STATIC terrain_field.c terrain_field.h terrain_range.c terrain_range_lofoten.c
    range_place.c range_place.h
    terrain_atlas.c terrain_atlas.h terrain_surface.c terrain_surface.h
    terrain_mesh.c terrain_mesh.h water_mesh.c water_mesh.h
    water_check.c water_check.h water_map.c water_map.h cell_index.c cell_index.h
    coast.c coast.h coast_parts.h coast_grid.c coast_height.c coast_passage.c coast_site.c
    coast_place.c coast_place.h coast_routes.c coast_routes.h
    settle.c settle.h settle_parts.h settle_quay.c settle_house.c settle_place.c
    boulders.c boulders.h world_random.h
    world_lay.c world_lay.h world_parts.h world_check.c world_mesh.c world_mesh.h mesh_face.h
    world_draw.c world_draw.h world_shape.h world_building.c world_village.c
    world_landmark.c site_samples.h
    traffic.c traffic.h traffic_parts.h traffic_time.c
    world_make.c world_make.h world_ocean.c world_ocean.h world_style.h world_style_lofoten.c
    land_map.c land_map.h site_ground.c site_ground.h "${range_data}" "${style_data}")
target_include_directories(proteus_worldgen PUBLIC ${PROJECT_SOURCE_DIR}/src
    PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_compile_options(proteus_worldgen PRIVATE ${PROTEUS_WARNINGS})
target_link_libraries(proteus_worldgen PUBLIC proteus_boat_core) # Routes.
if(NOT APPLE AND NOT MSVC)
  target_link_libraries(proteus_worldgen PRIVATE m)
endif()
