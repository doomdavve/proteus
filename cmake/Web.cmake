# The browser build (docs/BROWSER_CLIENT_PLAN.md), included instead of the native modules:
#   source ../emsdk/emsdk_env.sh   # the version in cmake/emsdk-version
#   emcmake cmake -S . -B build-web -DCMAKE_BUILD_TYPE=Release
#   cmake --build build-web -j && node tests/web/run_gpu.cjs
# It makes the game's page, build-web/index.html, and programs for run_gpu.cjs: the two GPU validators
# and a frame cost measurement. The game's sources are the native ones; files named *_web.c replace
# what a browser does differently.
file(STRINGS cmake/emsdk-version PROTEUS_EMSDK_VERSION LIMIT_COUNT 1)
if(NOT EMSCRIPTEN_VERSION VERSION_EQUAL PROTEUS_EMSDK_VERSION)
  message(FATAL_ERROR "The browser build needs Emscripten ${PROTEUS_EMSDK_VERSION}, not ${EMSCRIPTEN_VERSION}")
endif()

# The programs' files are packed under the root of their virtual file system, their working directory.
set(PROTEUS_RUNTIME_SOURCE_DIR "")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR})
include(cmake/SunVox.cmake)
find_package(Threads REQUIRED)
foreach(module core worldgen scenery json plugins session render platform audio music net)
  add_subdirectory(src/${module})
endforeach()
add_subdirectory(apps/wake_velocity)

# A program for tests/web/run_gpu.cjs: NAME.js, NAME.wasm and NAME.data with the asset DIRECTORIES.
# SDL's WebGPU backend waits for the browser inside C calls, which JSPI makes possible.
function(proteus_web_program name)
  target_link_libraries(${name} PRIVATE proteus_gpu_sdl proteus_sdl_shell SDL3::SDL3-static)
  target_compile_options(${name} PRIVATE ${PROTEUS_WARNINGS})
  target_link_options(${name} PRIVATE -sJSPI -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=8MB
    -sEXIT_RUNTIME=1 -sENVIRONMENT=web -sEXPORTED_RUNTIME_METHODS=FS,callMain)
  foreach(directory IN LISTS ARGN)
    target_link_options(${name} PRIVATE
      "SHELL:--preload-file \"${PROJECT_SOURCE_DIR}/assets/${directory}@/assets/${directory}\"")
  endforeach()
endfunction()

add_executable(validate_gpu_sdl tests/render/validate_gpu_sdl.c)
target_include_directories(validate_gpu_sdl PRIVATE apps)
proteus_web_program(validate_gpu_sdl shaders/sdl/generated fonts textures geometry/river geometry/outer)
add_executable(validate_gpu_sdl_sea tests/render/validate_gpu_sdl_sea.c)
proteus_web_program(validate_gpu_sdl_sea shaders/sdl/generated)
add_executable(web_frame_cost tools/web_frame_cost.c)
proteus_web_program(web_frame_cost shaders/sdl/generated geometry/river geometry/outer)

# The page. Every map is in one download until BC3 fetches them when chosen.
target_compile_options(wake_velocity PRIVATE ${PROTEUS_WARNINGS})
proteus_web_program(wake_velocity shaders/sdl/generated fonts textures title geometry worlds)
configure_file(web/index.html ${PROJECT_BINARY_DIR}/index.html COPYONLY)
configure_file(web/shell.js ${PROJECT_BINARY_DIR}/shell.js COPYONLY)
