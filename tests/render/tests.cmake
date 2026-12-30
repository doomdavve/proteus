# tests/render: registered from tests/tests.cmake in the project root's directory scope.

add_executable(validate_boat_flag tests/render/validate_boat_flag.c)
target_link_libraries(validate_boat_flag PRIVATE proteus_scene)
target_compile_options(validate_boat_flag PRIVATE
  $<$<C_COMPILER_ID:AppleClang,Clang,GNU>:-Wall;-Wextra;-Wpedantic>)
add_test(NAME boat_flag_cloth COMMAND validate_boat_flag)
add_executable(validate_cargo_decal tests/render/validate_cargo_decal.c)
target_link_libraries(validate_cargo_decal PRIVATE proteus_scene)
target_compile_options(validate_cargo_decal PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME cargo_shadow_geometry COMMAND validate_cargo_decal)
add_test(NAME boat_lighting_qualification_contract COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/render/validate_boat_lighting_qualification.py
  $<TARGET_FILE:boat_water_review>)
set_tests_properties(boat_lighting_qualification_contract PROPERTIES LABELS "cpu;slow"
  TIMEOUT 240)
add_executable(validate_boat_skin tests/render/validate_boat_skin.c)
target_link_libraries(validate_boat_skin PRIVATE proteus_scene)
target_compile_options(validate_boat_skin PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME boat_skin COMMAND validate_boat_skin)
set_tests_properties(boat_skin PROPERTIES LABELS "render;cpu")

add_executable(validate_boat_minimap tests/render/validate_boat_minimap.c)
target_link_libraries(validate_boat_minimap PRIVATE proteus_scene proteus_file)
target_compile_options(validate_boat_minimap PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME boat_minimap COMMAND validate_boat_minimap)
add_test(NAME boat_minimap.cartoon COMMAND validate_boat_minimap
  ${PROJECT_SOURCE_DIR}/assets/worlds/lofoten/world.pack)
set_tests_properties(boat_minimap boat_minimap.cartoon PROPERTIES
  PASS_REGULAR_EXPRESSION "boat_minimap=ok")
# Adventure A2.5: the local view's queries, tiles and water do not grow with distant map.
add_executable(validate_boat_map_scaling tests/render/validate_boat_map_scaling.c)
target_link_libraries(validate_boat_map_scaling PRIVATE proteus_scene proteus_file)
target_compile_options(validate_boat_map_scaling PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME boat_map_scaling COMMAND validate_boat_map_scaling)
set_tests_properties(boat_map_scaling PROPERTIES PASS_REGULAR_EXPRESSION "boat_map_scaling=ok")
add_test(NAME boat_river_benchmark_options COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/render/validate_boat_water_benchmark.py
  $<TARGET_FILE:boat_water_review> --options)

add_executable(validate_waterfront_actors tests/render/validate_waterfront_actors.c)
target_link_libraries(validate_waterfront_actors PRIVATE proteus_scene)
target_compile_options(validate_waterfront_actors PRIVATE
  $<$<C_COMPILER_ID:AppleClang,Clang,GNU>:-Wall;-Wextra;-Wpedantic>
)
add_test(NAME waterfront_actors COMMAND validate_waterfront_actors)

add_executable(validate_city_dressing tests/render/validate_city_dressing.c)
target_link_libraries(validate_city_dressing PRIVATE proteus_scene proteus_file)
target_compile_options(validate_city_dressing PRIVATE
  $<$<C_COMPILER_ID:AppleClang,Clang,GNU>:-Wall;-Wextra;-Wpedantic>
)
add_test(NAME city_dressing COMMAND validate_city_dressing)
add_executable(validate_harbor_view tests/render/validate_harbor_view.c)
target_link_libraries(validate_harbor_view PRIVATE proteus_scene)
target_compile_options(validate_harbor_view PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME harbor_view COMMAND validate_harbor_view)
set_tests_properties(harbor_view PROPERTIES LABELS "cpu;quick")

# M1 marina site: shipped layout, dimension/attachment rejection and maximum-capacity checks.
add_executable(validate_scene_site tests/render/validate_scene_site.c)
target_link_libraries(validate_scene_site PRIVATE proteus_plugins proteus_boat_session)
target_compile_options(validate_scene_site PRIVATE
  $<$<C_COMPILER_ID:AppleClang,Clang,GNU>:-Wall;-Wextra;-Wpedantic>)
add_test(NAME scene_site COMMAND validate_scene_site)
set_tests_properties(scene_site PROPERTIES LABELS "cpu;slow" WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(validate_renderer3d tests/render/validate_renderer3d.c)
target_link_libraries(validate_renderer3d PRIVATE proteus_scene)
target_compile_options(validate_renderer3d PRIVATE
  $<$<C_COMPILER_ID:AppleClang,Clang,GNU>:-Wall;-Wextra;-Wpedantic>
)
add_test(NAME renderer3d_is_valid COMMAND validate_renderer3d)
add_executable(validate_waterfront_lighting tests/render/validate_waterfront_lighting.c)
target_link_libraries(validate_waterfront_lighting PRIVATE proteus_scene)
target_compile_options(validate_waterfront_lighting PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME waterfront_lighting COMMAND validate_waterfront_lighting)
add_test(NAME waterfront_lighting_sky COMMAND validate_waterfront_lighting --sky-check)
add_executable(validate_boat_screen tests/render/validate_boat_screen.c)
target_link_libraries(validate_boat_screen PRIVATE proteus_scene)
target_compile_options(validate_boat_screen PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME boat_screen COMMAND validate_boat_screen)
add_executable(validate_waterfront_grade tests/render/validate_waterfront_grade.c)
target_link_libraries(validate_waterfront_grade PRIVATE proteus_scene)
target_compile_options(validate_waterfront_grade PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME waterfront_grade COMMAND validate_waterfront_grade)
add_executable(validate_waterfront_lights tests/render/validate_waterfront_lights.c)
target_link_libraries(validate_waterfront_lights PRIVATE proteus_scene)
target_compile_options(validate_waterfront_lights PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME waterfront_lights COMMAND validate_waterfront_lights)
if(PROTEUS_GPU_TESTS)
  add_test(NAME boat_player_wake_gpu_screenshot COMMAND wake_study --player-wake --time 9
    --screenshot ${CMAKE_CURRENT_BINARY_DIR}/boat-player-wake-gpu.png)
  add_test(NAME boat_player_wake_gpu_aa_screenshot COMMAND wake_study --player-wake --current --waves
    --gpu-aa --time 9 --screenshot ${CMAKE_CURRENT_BINARY_DIR}/boat-player-wake-gpu-aa.png)
  set_tests_properties(boat_player_wake_gpu_screenshot boat_player_wake_gpu_aa_screenshot
    PROPERTIES LABELS "gpu" RESOURCE_LOCK gpu)
  add_test(NAME boat_environment_gpu_screenshot COMMAND wake_velocity --current --crossing-wake
    --waves --gpu-aa --time 9 --screenshot ${CMAKE_CURRENT_BINARY_DIR}/boat-environment-gpu.png)
  set_tests_properties(boat_environment_gpu_screenshot PROPERTIES LABELS "gpu" RESOURCE_LOCK gpu)
  # The renderer the game uses: each case also repeats a basin, river, Nordic, history, HDR, AA and
  # rearview pass.
  foreach(case light-clusters water-history scene-depth wake-stamp culling detail presentation
      lifecycle)
    string(REPLACE "-" "_" name ${case})
    add_test(NAME sdl_water_${name} COMMAND boat_water_review --check-${case})
    set_tests_properties(sdl_water_${name} PROPERTIES LABELS "gpu" RESOURCE_LOCK gpu TIMEOUT 60
      PASS_REGULAR_EXPRESSION "sdl_water_${case}=ok")
  endforeach()
  add_test(NAME boat_river_benchmark_contract COMMAND ${Python3_EXECUTABLE}
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/render/validate_boat_water_benchmark.py
    $<TARGET_FILE:boat_water_review>)
  set_tests_properties(boat_river_benchmark_contract PROPERTIES LABELS "gpu" RESOURCE_LOCK gpu
    TIMEOUT 240)
  add_test(NAME boat_ghost_gpu_screenshot COMMAND wake_velocity --gpu-aa
    --ghost ${BOAT_REPLAY_TEST_DIR}/replay-fixture.run --time 0
    --data-dir ${BOAT_REPLAY_TEST_DIR}/profile
    --screenshot ${CMAKE_CURRENT_BINARY_DIR}/boat-ghost-gpu.png)
  add_test(NAME boat_replay_gpu_screenshot COMMAND wake_velocity --gpu-aa
    --replay ${BOAT_REPLAY_TEST_DIR}/replay-fixture.run --time 5
    --data-dir ${BOAT_REPLAY_TEST_DIR}/profile
    --screenshot ${CMAKE_CURRENT_BINARY_DIR}/boat-replay-gpu.png)
  set_tests_properties(boat_ghost_gpu_screenshot boat_replay_gpu_screenshot
    PROPERTIES FIXTURES_REQUIRED boat_recording LABELS "gpu" RESOURCE_LOCK gpu)
  add_test(NAME boat_gpu_screenshot COMMAND wake_velocity --location outer --gpu --time 3
    --screenshot ${CMAKE_CURRENT_BINARY_DIR}/boat-gpu.png)
  add_test(NAME boat_gpu_aa_screenshot COMMAND wake_velocity --location outer --gpu --gpu-aa --time 3
    --screenshot ${CMAKE_CURRENT_BINARY_DIR}/boat-gpu-aa.png)
  add_test(NAME boat_wave_gpu_screenshot COMMAND wake_velocity --location outer --gpu-aa --waves
    --camera-distance 12 --camera-height 6 --time 2.9
    --screenshot ${CMAKE_CURRENT_BINARY_DIR}/boat-wave-gpu.png)
  add_test(NAME wake_velocity_work_gpu_screenshot COMMAND wake_velocity --package proteus.outer-work --gpu --time 3 --screenshot ${CMAKE_CURRENT_BINARY_DIR}/wake-work-berth-gpu.png)
  add_test(NAME wake_velocity_work_delivered_gpu_screenshot COMMAND wake_velocity --package proteus.outer-work --gpu --time 14 --screenshot ${CMAKE_CURRENT_BINARY_DIR}/wake-work-delivered-gpu.png)
  set_tests_properties(wake_velocity_work_gpu_screenshot wake_velocity_work_delivered_gpu_screenshot
    PROPERTIES LABELS "gpu" RESOURCE_LOCK gpu)
  add_test(NAME boat_basin_gpu_screenshot COMMAND wake_velocity --time 0
    --screenshot ${CMAKE_CURRENT_BINARY_DIR}/boat-basin-gpu.png)
  add_test(NAME boat_water_style_nordic COMMAND wake_velocity --no-audio --renderer gpu
    --location basin --water-style nordic --time 9
    --screenshot ${CMAKE_CURRENT_BINARY_DIR}/boat-nordic.png)
  add_test(NAME boat_water_style_outer COMMAND wake_velocity --no-audio --renderer gpu
    --location outer --water-style nordic --gpu-aa --daylight sunset --time 3
    --screenshot ${CMAKE_CURRENT_BINARY_DIR}/boat-nordic-outer.png)
  add_test(NAME boat_water_style_lofoten COMMAND wake_velocity --no-audio --renderer gpu
    --world lofoten --water-style nordic --gpu-aa --lighting-hour 18 --time 3
    --screenshot ${CMAKE_CURRENT_BINARY_DIR}/boat-nordic-lofoten.png)
  add_test(NAME boat_water_style_auto COMMAND ${Python3_EXECUTABLE}
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/render/validate_water_style.py $<TARGET_FILE:wake_velocity>)
  set_tests_properties(boat_water_style_nordic boat_water_style_outer boat_water_style_lofoten
    boat_water_style_auto
    PROPERTIES LABELS "gpu" RESOURCE_LOCK gpu)
  add_test(NAME boat_basin_gpu_aa_screenshot COMMAND wake_velocity --gpu-aa --time 0
    --screenshot ${CMAKE_CURRENT_BINARY_DIR}/boat-basin-gpu-aa.png)
  add_test(NAME boat_course_gpu_screenshot COMMAND wake_velocity --course --gpu-aa --time 0
    --data-dir ${BOAT_REPLAY_TEST_DIR}/profile
    --screenshot ${CMAKE_CURRENT_BINARY_DIR}/boat-course-gpu.png)
  add_test(NAME boat_basin_wave_gpu_screenshot COMMAND wake_velocity --waves --gpu-aa --time 1.8
    --screenshot ${CMAKE_CURRENT_BINARY_DIR}/boat-basin-wave-gpu.png)
  set_tests_properties(boat_basin_wave_gpu_screenshot PROPERTIES LABELS "gpu" RESOURCE_LOCK gpu)
  set_tests_properties(boat_basin_gpu_screenshot boat_basin_gpu_aa_screenshot boat_course_gpu_screenshot
    PROPERTIES LABELS "gpu" RESOURCE_LOCK gpu)
  set_tests_properties(boat_gpu_screenshot boat_gpu_aa_screenshot boat_wave_gpu_screenshot
    PROPERTIES LABELS "gpu" RESOURCE_LOCK gpu)
  add_test(NAME sdl_city_fixture COMMAND gpu_fixture --city --check)
  set_tests_properties(sdl_city_fixture PROPERTIES LABELS "gpu" RESOURCE_LOCK gpu TIMEOUT 60
    PASS_REGULAR_EXPRESSION "gpu_fixture=ok")
endif()

# TW4b: the chase camera keeps out of a generated world's land.
add_executable(validate_boat_camera tests/render/validate_boat_camera.c)
target_link_libraries(validate_boat_camera PRIVATE proteus_scene)
target_compile_options(validate_boat_camera PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME boat_camera COMMAND validate_boat_camera)
set_tests_properties(boat_camera PROPERTIES LABELS "render;cpu;quick"
  PASS_REGULAR_EXPRESSION "boat_camera=ok")

# Detail levels and window streaming of the static map, without a display.
add_executable(validate_waterfront_detail tests/render/validate_waterfront_detail.c)
add_dependencies(validate_waterfront_detail proteus_assets)
target_link_libraries(validate_waterfront_detail PRIVATE proteus_scene)
target_compile_options(validate_waterfront_detail PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME waterfront_detail COMMAND validate_waterfront_detail)
set_tests_properties(waterfront_detail PROPERTIES LABELS "render;cpu;quick"
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
  PASS_REGULAR_EXPRESSION "waterfront_detail=ok")

add_executable(validate_waterfront_slopes tests/render/validate_waterfront_slopes.c)
add_dependencies(validate_waterfront_slopes proteus_assets)
target_link_libraries(validate_waterfront_slopes PRIVATE proteus_scene)
target_compile_options(validate_waterfront_slopes PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME waterfront_slopes COMMAND validate_waterfront_slopes)
set_tests_properties(waterfront_slopes PROPERTIES LABELS "render;cpu"
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
  PASS_REGULAR_EXPRESSION "waterfront_slopes=ok")

# RE3.3a: verify offline SDL_shadercross manifest, HLSL hashes, reflection and C bundle.
add_test(NAME sdl_shaders_manifest COMMAND ${Python3_EXECUTABLE}
  ${CMAKE_CURRENT_SOURCE_DIR}/tools/compile_sdl_shaders.py --check
  --root ${CMAKE_CURRENT_SOURCE_DIR})
set_tests_properties(sdl_shaders_manifest PROPERTIES LABELS "render;cpu;quick"
  PASS_REGULAR_EXPRESSION "sdl_shaders_manifest=ok")
# RE3.2-RE3.3: display-free SDL_GPU math/packing/batching/shader/viewport/timer tests + live Metal check.
add_executable(validate_gpu_sdl tests/render/validate_gpu_sdl.c)
add_dependencies(validate_gpu_sdl proteus_assets)
target_include_directories(validate_gpu_sdl PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/apps)
target_link_libraries(validate_gpu_sdl PRIVATE proteus_gpu_sdl proteus_sdl_shell)
target_compile_options(validate_gpu_sdl PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME gpu_sdl COMMAND validate_gpu_sdl)
set_tests_properties(gpu_sdl PROPERTIES LABELS "render;cpu;quick"
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
  PASS_REGULAR_EXPRESSION "gpu_sdl=ok")
# The drawn ambient sea against the CPU sea that moves the boat.
add_executable(validate_gpu_sdl_sea tests/render/validate_gpu_sdl_sea.c)
target_link_libraries(validate_gpu_sdl_sea PRIVATE proteus_gpu_sdl proteus_sdl_shell
  SDL3::SDL3-static)
target_compile_options(validate_gpu_sdl_sea PRIVATE ${PROTEUS_WARNINGS})
# Counts through macOS malloc zones, so only there.
if(APPLE)
  add_executable(validate_gpu_sdl_allocations tests/render/validate_gpu_sdl_allocations.c)
  target_link_libraries(validate_gpu_sdl_allocations PRIVATE proteus_gpu_sdl proteus_sdl_shell)
  target_compile_options(validate_gpu_sdl_allocations PRIVATE ${PROTEUS_WARNINGS} -fno-builtin)
  if(PROTEUS_GPU_TESTS)
    add_test(NAME gpu_sdl_allocations COMMAND validate_gpu_sdl_allocations)
    set_tests_properties(gpu_sdl_allocations PROPERTIES LABELS "gpu" RESOURCE_LOCK gpu TIMEOUT 30
      WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
      PASS_REGULAR_EXPRESSION "gpu_sdl_allocations=ok")
  endif()
endif()
if(PROTEUS_GPU_TESTS)
  add_test(NAME gpu_sdl_sea COMMAND validate_gpu_sdl_sea)
  set_tests_properties(gpu_sdl_sea PROPERTIES LABELS "gpu" RESOURCE_LOCK gpu TIMEOUT 30
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    PASS_REGULAR_EXPRESSION "gpu_sdl_sea=ok")
  add_test(NAME gpu_sdl_window COMMAND validate_gpu_sdl --window)
  set_tests_properties(gpu_sdl_window PROPERTIES LABELS "gpu" RESOURCE_LOCK gpu TIMEOUT 30
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    PASS_REGULAR_EXPRESSION "gpu_sdl_window=ok")
endif()

add_executable(validate_boat_hud_layout tests/render/validate_boat_hud_layout.c)
target_link_libraries(validate_boat_hud_layout PRIVATE proteus_scene)
target_compile_options(validate_boat_hud_layout PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME boat_hud_layout COMMAND validate_boat_hud_layout)
set_tests_properties(boat_hud_layout PROPERTIES LABELS "cpu;quick")
add_executable(validate_boat_quay_view tests/render/validate_boat_quay_view.c)
target_link_libraries(validate_boat_quay_view PRIVATE proteus_scene)
target_compile_options(validate_boat_quay_view PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME boat_quay_view COMMAND validate_boat_quay_view)
set_tests_properties(boat_quay_view PROPERTIES LABELS "cpu;quick")
add_executable(validate_boat_radio_view tests/render/validate_boat_radio_view.c)
target_link_libraries(validate_boat_radio_view PRIVATE proteus_scene)
target_compile_options(validate_boat_radio_view PRIVATE ${PROTEUS_WARNINGS})
add_test(NAME boat_radio_view COMMAND validate_boat_radio_view)
set_tests_properties(boat_radio_view PROPERTIES LABELS "cpu;quick"
  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
