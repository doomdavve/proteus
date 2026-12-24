# SV1d: user-data file helpers (atomic save with backup, bounded listing).
add_library(proteus_file STATIC boat_file.c boat_file.h)
target_include_directories(proteus_file PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_compile_options(proteus_file PRIVATE ${PROTEUS_WARNINGS})

# Process monotonic clock and sleep. Works before a window exists.
add_library(proteus_host_clock STATIC host_clock.c host_clock.h)
target_include_directories(proteus_host_clock PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_compile_options(proteus_host_clock PRIVATE ${PROTEUS_WARNINGS})

# Absolute-deadline frame pacing with a vsync backstop for windowed loops (sleeps; not core).
add_library(proteus_frame_pacer STATIC frame_pacer.c frame_pacer.h)
if(EMSCRIPTEN)
  target_sources(proteus_frame_pacer PRIVATE frame_pacer_web.c) # Waits for animation frames.
else()
  target_sources(proteus_frame_pacer PRIVATE frame_pacer_wait.c)
endif()
target_include_directories(proteus_frame_pacer PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(proteus_frame_pacer PRIVATE proteus_host_clock)
target_compile_options(proteus_frame_pacer PRIVATE ${PROTEUS_WARNINGS})

# Raylib-free RGBA8 image buffer and bounded PNG decoder/encoder (stb_image / stb_image_write).
add_library(proteus_image STATIC boat_image.c boat_image.h boat_image_stb.c boat_image_stb.h)
target_include_directories(proteus_image PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_compile_options(proteus_image PRIVATE ${PROTEUS_WARNINGS})
if(UNIX)
  target_link_libraries(proteus_image PUBLIC m)
endif()
set_source_files_properties(boat_image_stb.c PROPERTIES COMPILE_OPTIONS
  "$<$<C_COMPILER_ID:AppleClang,Clang,GNU>:-w>$<$<C_COMPILER_ID:MSVC>:/W0>")

# Raylib-free AngelCode BMFont (.fnt) parser, text measurer and embedded 5x7 fallback font.
add_library(proteus_bmfont STATIC boat_bmfont.c boat_bmfont.h)
target_include_directories(proteus_bmfont PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(proteus_bmfont PUBLIC proteus_image)
target_compile_options(proteus_bmfont PRIVATE ${PROTEUS_WARNINGS})

# Per-frame keyboard, text and mouse state. Pure data; no SDL.
add_library(proteus_host_input STATIC host_input.c host_input.h)
target_include_directories(proteus_host_input PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_compile_options(proteus_host_input PRIVATE ${PROTEUS_WARNINGS})
if(UNIX)
  target_link_libraries(proteus_host_input PUBLIC m)
endif()

# Raylib-free SDL3 window, input event and monotonic clock shell.
add_library(proteus_sdl_shell STATIC sdl_shell.c sdl_shell.h)
target_include_directories(proteus_sdl_shell PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(proteus_sdl_shell PUBLIC proteus_host_input PRIVATE SDL3::SDL3-static)
target_compile_options(proteus_sdl_shell PRIVATE ${PROTEUS_WARNINGS})
# Raylib-free SDL3 playback device and its sources.
add_library(proteus_sdl_audio STATIC sdl_audio.c sdl_audio.h)
target_include_directories(proteus_sdl_audio PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(proteus_sdl_audio PRIVATE SDL3::SDL3-static)
target_compile_options(proteus_sdl_audio PRIVATE ${PROTEUS_WARNINGS})
