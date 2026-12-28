# Race R0: measured shortened river route, source contracts and CPU captures.
add_executable(boat_race_trial boat_race_trial.c boat_race_plugin.c boat_race_plugin.h)
target_include_directories(boat_race_trial PRIVATE ${PROJECT_SOURCE_DIR})
target_link_libraries(boat_race_trial PRIVATE proteus_boat_session proteus_plugins
  proteus_plugin_catalog)
target_compile_options(boat_race_trial PRIVATE ${PROTEUS_WARNINGS})

add_executable(terrain_bake terrain_bake.c)
target_link_libraries(terrain_bake PRIVATE proteus_worldgen)
target_compile_options(terrain_bake PRIVATE ${PROTEUS_WARNINGS})

# Whole worlds from a seed, without Python.
add_executable(world_make world_make.c)
target_link_libraries(world_make PRIVATE proteus_world_write proteus_made_worlds proteus_file proteus_host_clock)
target_compile_options(world_make PRIVATE ${PROTEUS_WARNINGS})

# Native code for the Python world bake (tools/route_search.py and tools/worldgen.py load it).
function(add_bake_library name)
  add_library(${name} SHARED ${ARGN})
  target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
  target_compile_options(${name} PRIVATE ${PROTEUS_WARNINGS}
    $<$<AND:$<CONFIG:Debug>,$<C_COMPILER_ID:AppleClang,Clang,GNU>>:-O2>) # Bakes call these a lot.
  if(PROTEUS_SANITIZED) # Python cannot load a sanitized library; the C tests cover that build.
    target_compile_options(${name} PRIVATE -fno-sanitize=all)
    target_link_options(${name} PRIVATE -fno-sanitize=all)
  endif()
  set_target_properties(${name} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}" LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    WINDOWS_EXPORT_ALL_SYMBOLS ON)
  if(NOT APPLE AND NOT MSVC)
    target_link_libraries(${name} PRIVATE m)
  endif()
endfunction()
set(route_core ${PROJECT_SOURCE_DIR}/src/core/boat_route)
set(route_sources ${route_core}_search.c ${route_core}_round.c ${route_core}_harbour.c
  ${route_core}_voyage.c ${route_core}_path.c ${route_core}_arc.c ${route_core}_leg.c)
add_bake_library(route_search ${route_sources})
set(worldgen ${PROJECT_SOURCE_DIR}/src/worldgen)
add_bake_library(worldgen ${worldgen}/water_mesh.c ${worldgen}/water_check.c ${worldgen}/water_map.c
  ${worldgen}/cell_index.c ${worldgen}/land_map.c
  ${worldgen}/site_ground.c ${worldgen}/terrain_atlas.c ${worldgen}/terrain_field.c
  ${worldgen}/range_place.c ${worldgen}/coast.c ${worldgen}/coast_grid.c ${worldgen}/coast_height.c
  ${worldgen}/coast_passage.c ${worldgen}/coast_site.c
  ${worldgen}/coast_place.c ${worldgen}/coast_routes.c
  ${worldgen}/settle.c ${worldgen}/settle_quay.c ${worldgen}/settle_house.c ${worldgen}/settle_place.c
  ${worldgen}/boulders.c ${worldgen}/world_lay.c ${worldgen}/world_check.c
  ${worldgen}/world_mesh.c ${worldgen}/world_draw.c ${worldgen}/world_building.c
  ${worldgen}/world_village.c ${worldgen}/world_landmark.c
  ${worldgen}/traffic.c ${worldgen}/traffic_time.c ${route_sources})

add_library(proteus_review_sdl_host STATIC review_sdl_host.c review_sdl_host.h)
target_include_directories(proteus_review_sdl_host PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(proteus_review_sdl_host PUBLIC proteus_sdl_shell proteus_gpu_sdl
  proteus_frame_pacer PRIVATE proteus_file)
target_compile_definitions(proteus_review_sdl_host PRIVATE
  PROTEUS_REVIEW_SOURCE_DIR="${PROJECT_SOURCE_DIR}"
)
target_compile_options(proteus_review_sdl_host PRIVATE ${PROTEUS_WARNINGS})

# Reproducible, scenery-only title sample at the original bridge-lookback camera.
add_executable(title_backdrop title_backdrop.c)
target_link_libraries(title_backdrop PRIVATE proteus_review_sdl_host)
target_compile_options(title_backdrop PRIVATE ${PROTEUS_WARNINGS})

add_executable(gpu_fixture gpu_fixture.c)
target_link_libraries(gpu_fixture PRIVATE proteus_review_sdl_host)
target_compile_options(gpu_fixture PRIVATE
  $<$<C_COMPILER_ID:AppleClang,Clang,GNU>:-Wall;-Wextra;-Wpedantic>
)
add_dependencies(gpu_fixture proteus_assets)
add_dependencies(title_backdrop proteus_assets)
add_dependencies(boat_race_trial proteus_assets)
execute_process(COMMAND git rev-parse --short HEAD WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
  OUTPUT_VARIABLE BOAT_BENCH_REV OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT BOAT_BENCH_REV)
  set(BOAT_BENCH_REV unknown)
endif()
execute_process(COMMAND git status --porcelain --untracked-files=no
  WORKING_DIRECTORY ${PROJECT_SOURCE_DIR} OUTPUT_VARIABLE BOAT_BENCH_DIRTY)
if(BOAT_BENCH_DIRTY)
  string(APPEND BOAT_BENCH_REV "-dirty")
endif()
add_executable(boat_benchmark boat_benchmark.c)
target_link_libraries(boat_benchmark PRIVATE proteus_boat_drive)
target_compile_definitions(boat_benchmark PRIVATE
  BOAT_BENCH_BUILD="${BOAT_BENCH_REV}/${CMAKE_BUILD_TYPE}/${CMAKE_C_COMPILER_ID}-${CMAKE_C_COMPILER_VERSION}"
  BOAT_BENCH_PLATFORM="${CMAKE_SYSTEM_NAME}/${CMAKE_SYSTEM_PROCESSOR}")
target_compile_options(boat_benchmark PRIVATE
  $<$<C_COMPILER_ID:AppleClang,Clang,GNU>:-Wall;-Wextra;-Wpedantic>)
add_executable(boat_water_review boat_water_review.c)
add_dependencies(boat_water_review proteus_assets)
target_compile_definitions(boat_water_review PRIVATE
  BOAT_BENCH_BUILD="${BOAT_BENCH_REV}/${CMAKE_BUILD_TYPE}/${CMAKE_C_COMPILER_ID}-${CMAKE_C_COMPILER_VERSION}"
  BOAT_BENCH_PLATFORM="${CMAKE_SYSTEM_NAME}/${CMAKE_SYSTEM_PROCESSOR}")
add_executable(boat_banking_review boat_banking_review.c)
add_dependencies(boat_banking_review proteus_assets)

add_executable(boat_flag_review boat_flag_review.c)
add_dependencies(boat_flag_review proteus_assets)
add_executable(boat_fleet_review boat_fleet_review.c)
add_dependencies(boat_fleet_review proteus_assets)
foreach(target boat_banking_review boat_flag_review boat_fleet_review)
  target_link_libraries(${target} PRIVATE proteus_boat_session)
endforeach()
# The drive library adds boat_profile statistics to the session.
target_link_libraries(boat_water_review PRIVATE proteus_review_sdl_host proteus_boat_drive)
target_compile_options(boat_water_review PRIVATE ${PROTEUS_WARNINGS})
# P3.3b display-free objective inspection and native checkpoint/seek review.
add_executable(boat_plugin_review boat_plugin_review.c ${PROJECT_SOURCE_DIR}/apps/wake_velocity/wake_velocity_plugin.c)
target_link_libraries(boat_plugin_review PRIVATE proteus_plugins proteus_wake_objective proteus_plugin_catalog proteus_boat_session proteus_scene)
target_compile_options(boat_plugin_review PRIVATE ${PROTEUS_WARNINGS})

# P3 runtime qualification: explicit measurements, never timing-sensitive CTest assertions.
add_executable(boat_plugin_bench boat_plugin_bench.c)
target_link_libraries(boat_plugin_bench PRIVATE proteus_plugins proteus_boat_session)
target_compile_options(boat_plugin_bench PRIVATE ${PROTEUS_WARNINGS})
# Graphics G4: each map's water atlas sidecar rebakes byte for byte from its compiled water.
add_executable(water_atlas_bake water_atlas_bake.c)
target_link_libraries(water_atlas_bake PRIVATE proteus_boat_scenery proteus_boat_deflate
  proteus_image)
target_compile_options(water_atlas_bake PRIVATE ${PROTEUS_WARNINGS})

# Graphics G5c: each map's ambient occlusion sidecar rebakes byte for byte from its scenery pack.
add_executable(ambient_bake ambient_bake.c)
target_link_libraries(ambient_bake PRIVATE proteus_boat_scenery proteus_boat_deflate)
target_compile_options(ambient_bake PRIVATE ${PROTEUS_WARNINGS})
add_executable(boat_bot boat_bot.c ${PROJECT_SOURCE_DIR}/src/platform/cli_usage.c)

add_executable(harbor_review harbor_review.c)
add_dependencies(harbor_review proteus_assets)
target_link_libraries(harbor_review PRIVATE proteus_scene)
target_compile_options(harbor_review PRIVATE ${PROTEUS_WARNINGS})

# Offline utilities consume validator fixtures without exposing them to applications.
get_property(PROTEUS_TOOL_TARGETS DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
foreach(target IN LISTS PROTEUS_TOOL_TARGETS)
  target_include_directories(${target} PRIVATE ${PROJECT_SOURCE_DIR}/tests ${PROJECT_SOURCE_DIR}/apps)
endforeach()

# AM0/AM1/AM2 native music tools use the mandatory SDK.
get_target_property(_am0_sunvox_library proteus_music_runtime PROTEUS_SUNVOX_LIBRARY)
if(NOT _am0_sunvox_library)
  message(FATAL_ERROR "proteus_music_runtime is missing PROTEUS_SUNVOX_LIBRARY")
endif()
add_library(proteus_music_am1 STATIC music_am1_render.c music_am1_render.h)
target_include_directories(proteus_music_am1 PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(proteus_music_am1 PUBLIC proteus_music_runtime)
target_compile_options(proteus_music_am1 PRIVATE ${PROTEUS_WARNINGS})
add_executable(music_audition music_audition.c)
proteus_stage_sunvox(music_audition)
set_property(TARGET music_audition PROPERTY PROTEUS_SUNVOX_LIBRARY "${_am0_sunvox_library}")
target_link_libraries(music_audition PRIVATE proteus_music_am1 proteus_review_sdl_host
  proteus_sdl_audio proteus_file)
add_dependencies(music_audition proteus_assets)
target_compile_options(music_audition PRIVATE ${PROTEUS_WARNINGS})
if(NOT WIN32)
  add_executable(music_am0_budget music_am0_budget.c)
  target_include_directories(music_am0_budget SYSTEM PRIVATE "${PROTEUS_SUNVOX_SDK}/headers")
  target_link_libraries(music_am0_budget PRIVATE ${CMAKE_DL_LIBS})
  if(NOT APPLE)
    target_link_libraries(music_am0_budget PRIVATE m)
  endif()
  target_compile_options(music_am0_budget PRIVATE ${PROTEUS_WARNINGS}
    $<$<C_COMPILER_ID:AppleClang,Clang,GNU>:-O2>)
endif()
