# Raylib-free scene evaluation, software 3D rasterizer, boat/course/cargo views, water meshes,
# minimap, lighting/grade/lights, and map-bound waterfront scenery.
add_library(proteus_scene STATIC
  boat_archipelago_view.c boat_archipelago_view.h
  boat_cabin.c boat_cabin.h
  boat_cargo_view.c boat_cargo_view.h
  boat_course_view.c boat_course_view.h
  boat_flag.c boat_flag.h
  boat_glyph.c boat_glyph.h
  boat_grodan.c boat_grodan.h
  boat_minimap.c boat_minimap.h
  boat_presentation.c boat_presentation.h
  boat_skin.c boat_skin.h
  boat_view.c boat_view.h
  boat_water_mesh.c boat_water_mesh.h
  renderer3d.c renderer3d.h
  waterfront.c waterfront.h
  waterfront_corner.c waterfront_corner.h
  waterfront_grade.c waterfront_grade.h
  waterfront_harbor_view.c waterfront_harbor_view.h
  waterfront_lighting.c waterfront_lighting.h
  waterfront_lights.c waterfront_lights.h
  waterfront_scene.c waterfront_scene.h)
target_link_libraries(proteus_scene PUBLIC proteus_boat_core proteus_boat_scenery proteus_image)
target_compile_options(proteus_scene PRIVATE ${PROTEUS_WARNINGS})

# Raylib-side presentation: UI, HUD, screen scaling, course/voyage overlays and cargo GPU upload.
option(PROTEUS_WARM_MENU "Warm daylight menus (OFF selects the cyan dusk menus)" ON)
add_library(proteus_render STATIC
  boat_raylib_types.h
  boat_cargo_view_gpu.c boat_cargo_view_gpu.h
  boat_course_hud.c boat_course_hud.h
  boat_ui.c boat_ui.h
  boat_hud.c boat_hud.h
  boat_voyage_view.c boat_voyage_view.h
  boat_screen.c boat_screen.h)
target_link_libraries(proteus_render PUBLIC proteus_scene raylib)
target_compile_definitions(proteus_render PUBLIC PROTEUS_WARM_MENU=$<BOOL:${PROTEUS_WARM_MENU}>)
target_compile_options(proteus_render PRIVATE ${PROTEUS_WARNINGS})

# GPU renderers, linked only by graphics executables.
add_library(proteus_gpu STATIC boat_gpu.c renderer_gpu.c waterfront_wake_stamp.c
  waterfront_water_history.c
  boat_rearview.c boat_rearview.h)
target_link_libraries(proteus_gpu PUBLIC proteus_render)
target_compile_options(proteus_gpu PRIVATE ${PROTEUS_WARNINGS})

if(NOT EMSCRIPTEN)
  # Raylib-free SDL_GPU 3D graphics backend over proteus_sdl_shell (RE3.2).
  set(_gpu_sdl_msl_header "${CMAKE_CURRENT_BINARY_DIR}/generated/render/gpu_sdl_shaders_msl.h")
  add_custom_command(
    OUTPUT "${_gpu_sdl_msl_header}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/generated/render"
    COMMAND ${CMAKE_COMMAND}
      -DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/gpu_sdl_shaders.metal
      -DOUTPUT=${_gpu_sdl_msl_header}
      -DSYMBOL=gpu_sdl_shaders_msl
      -DGUARD=PROTEUS_GPU_SDL_SHADERS_MSL_H
      -P ${PROJECT_SOURCE_DIR}/cmake/EmbedFile.cmake
    DEPENDS
      "${CMAKE_CURRENT_SOURCE_DIR}/gpu_sdl_shaders.metal"
      "${PROJECT_SOURCE_DIR}/cmake/EmbedFile.cmake"
    COMMENT "Embedding SDL_GPU Metal shaders"
  )
  add_library(proteus_gpu_sdl STATIC
    gpu_sdl_math.c gpu_sdl_math.h
    gpu_sdl_device.c gpu_sdl_device.h
    gpu_sdl_mesh.c gpu_sdl_mesh.h
    gpu_sdl_scene.c gpu_sdl_scene.h
    gpu_sdl_internal.h
    "${_gpu_sdl_msl_header}")
  target_include_directories(proteus_gpu_sdl PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
  target_link_libraries(proteus_gpu_sdl PUBLIC proteus_scene PRIVATE proteus_sdl_shell SDL3::SDL3-static)
  target_compile_options(proteus_gpu_sdl PRIVATE ${PROTEUS_WARNINGS})
endif()
