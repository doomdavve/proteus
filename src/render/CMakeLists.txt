# Raylib-free scene evaluation, software 3D rasterizer, boat/course/cargo views, water meshes,
# minimap, lighting/grade/lights, map-bound waterfront scenery, and 2D UI canvas/HUD/profiler.
option(PROTEUS_WARM_MENU "Warm daylight menus (OFF selects the cyan dusk menus)" ON)
add_library(proteus_scene STATIC
  boat_archipelago_view.c boat_archipelago_view.h
  boat_cabin.c boat_cabin.h
  boat_cargo_view.c boat_cargo_view.h
  boat_course_hud.c boat_course_hud.h
  boat_course_view.c boat_course_view.h
  boat_flag.c boat_flag.h
  boat_glyph.c boat_glyph.h
  boat_grodan.c boat_grodan.h
  boat_hud.c boat_hud.h
  boat_minimap.c boat_minimap.h
  boat_presentation.c boat_presentation.h
  boat_screen_layout.c boat_screen_layout.h
  boat_skin.c boat_skin.h
  boat_ui_canvas.c boat_ui_canvas.h
  boat_view.c boat_view.h
  boat_voyage_view.c boat_voyage_view.h
  boat_water_mesh.c boat_water_mesh.h
  profiler.c profiler.h
  renderer3d.c renderer3d.h
  waterfront.c waterfront.h
  waterfront_corner.c waterfront_corner.h
  waterfront_detail.c waterfront_detail.h
  waterfront_grade.c waterfront_grade.h
  waterfront_harbor_view.c waterfront_harbor_view.h
  waterfront_lighting.c waterfront_lighting.h
  waterfront_lights.c waterfront_lights.h
  waterfront_scene.c waterfront_scene.h)
target_link_libraries(proteus_scene PUBLIC proteus_boat_core proteus_boat_scenery proteus_image
  proteus_bmfont)
target_compile_definitions(proteus_scene PUBLIC PROTEUS_WARM_MENU=$<BOOL:${PROTEUS_WARM_MENU}>)
target_compile_options(proteus_scene PRIVATE ${PROTEUS_WARNINGS})

# Raylib-side presentation: UI canvas adapter, legacy UI/screen wrappers and cargo GPU upload.
add_library(proteus_render STATIC
  boat_raylib_types.h
  boat_cargo_view_gpu.c boat_cargo_view_gpu.h
  boat_ui_canvas_rl.c boat_ui_canvas_rl.h
  boat_ui.c boat_ui.h
  boat_screen.c boat_screen.h)
target_link_libraries(proteus_render PUBLIC proteus_scene proteus_file raylib)
target_compile_options(proteus_render PRIVATE ${PROTEUS_WARNINGS})

# GPU renderers, linked only by graphics executables.
add_library(proteus_gpu STATIC boat_gpu.c renderer_gpu.c waterfront_wake_stamp.c
  waterfront_water_history.c
  boat_rearview.c boat_rearview.h)
target_link_libraries(proteus_gpu PUBLIC proteus_render)
target_compile_options(proteus_gpu PRIVATE ${PROTEUS_WARNINGS})

if(NOT EMSCRIPTEN)
  # Raylib-free SDL_GPU 3D+2D graphics backend over proteus_sdl_shell (RE3.2-RE3.5).
  # Shaders are compiled offline via tools/compile_sdl_shaders.py into assets/shaders/sdl/generated/
  # and described by metadata in gpu_sdl_shaders_gen.h.
  add_library(proteus_gpu_sdl STATIC
    gpu_sdl_math.c gpu_sdl_math.h
    gpu_sdl_shaders_gen.h
    gpu_sdl_device.c gpu_sdl_device.h
    gpu_sdl_mesh.c gpu_sdl_mesh.h
    gpu_sdl_wake_stamp.c gpu_sdl_wake_stamp.h
    gpu_sdl_water_history.c gpu_sdl_water_history.h
    gpu_sdl_scene.c gpu_sdl_scene.h
    gpu_sdl_scene_geometry.c
    gpu_sdl_scene_shadows.c
    gpu_sdl_scene_water.c
    gpu_sdl_scene_post.c
    gpu_sdl_scene_internal.h
    gpu_sdl_rearview.c gpu_sdl_rearview.h
    gpu_sdl_ui.c gpu_sdl_ui.h
    gpu_sdl_internal.h)
  target_link_libraries(proteus_gpu_sdl PUBLIC proteus_scene PRIVATE proteus_sdl_shell SDL3::SDL3-static)
  target_compile_options(proteus_gpu_sdl PRIVATE ${PROTEUS_WARNINGS})
endif()
