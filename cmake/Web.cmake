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

# The page (web/shell.js). Its first download holds what the title needs and the music; it fetches
# the maps in PROTEUS_WEB_DOWNLOADS when a place is chosen, and SunVox's own Wasm library.
target_compile_options(wake_velocity PRIVATE ${PROTEUS_WARNINGS})
proteus_web_program(wake_velocity shaders/sdl/generated fonts textures title)
target_link_options(wake_velocity PRIVATE "SHELL:--exclude-file *.dxil --exclude-file *.msl --exclude-file *.spv")
foreach(file IN ITEMS assets/worlds/worlds.txt
    plugins/music-audition/plugin.json plugins/music-audition/main.lua plugins/music-audition/bank.json
    plugins/music-acid-wake/plugin.json plugins/music-acid-wake/main.lua
    plugins/music-acid-wake/bank.json
    plugins/music-fjords/plugin.json plugins/music-fjords/main.lua plugins/music-fjords/bank.json)
  string(REGEX REPLACE "^assets/" "" name ${file})
  target_link_options(wake_velocity PRIVATE
    "SHELL:--preload-file \"${PROJECT_SOURCE_DIR}/${file}@/assets/${name}\"")
  set_property(TARGET wake_velocity APPEND PROPERTY LINK_DEPENDS ${PROJECT_SOURCE_DIR}/${file})
endforeach()
set(PROTEUS_WEB_DOWNLOADS geometry/outer/scenery.bin geometry/outer/water_atlas.bin
  geometry/outer/ambient.bin geometry/river/scenery.bin geometry/archipelago/scenery.bin
  worlds/lofoten/world.pack worlds/lofoten/water_atlas.bin)
set(sizes "")
foreach(name IN LISTS PROTEUS_WEB_DOWNLOADS)
  configure_file(assets/${name} ${PROJECT_BINARY_DIR}/assets/${name} COPYONLY)
  file(SIZE ${PROJECT_SOURCE_DIR}/assets/${name} size)
  string(APPEND sizes "  \"${name}\": ${size},\n")
endforeach()
file(CONFIGURE OUTPUT ${PROJECT_BINARY_DIR}/downloads.js @ONLY
  CONTENT "// Written by cmake/Web.cmake: the files under assets/ that the page can fetch, in bytes.\nvar DOWNLOADS = {\n@sizes@};\n")
foreach(file sunvox.js sunvox.wasm)
  configure_file(${PROTEUS_SUNVOX_SDK}/js/lib/${file} ${PROJECT_BINARY_DIR}/${file} COPYONLY)
endforeach()
configure_file(web/index.html ${PROJECT_BINARY_DIR}/index.html COPYONLY)
configure_file(web/shell.js ${PROJECT_BINARY_DIR}/shell.js COPYONLY)
# No public rooms in a local build; tools/web/package.py names the published list.
file(CONFIGURE OUTPUT ${PROJECT_BINARY_DIR}/servers.json CONTENT "{\"version\": 1, \"servers\": []}\n")
configure_file(web/rooms.js ${PROJECT_BINARY_DIR}/rooms.js COPYONLY)
configure_file(web/sound_worklet.js ${PROJECT_BINARY_DIR}/sound_worklet.js COPYONLY)

# The notices of everything that the page's files contain.
get_filename_component(emscripten ${CMAKE_C_COMPILER} DIRECTORY)
set(licenses "")
foreach(entry IN ITEMS "SDL3|${PROJECT_BINARY_DIR}/sdl3-LICENSE.txt" "Lua|${PROJECT_BINARY_DIR}/lua-LICENSE.txt"
    "SunVox|${PROTEUS_SUNVOX_SDK}/docs/license/sunvox.txt" "SunDog|${PROTEUS_SUNVOX_SDK}/docs/license/sundog.txt"
    "libFLAC|${PROTEUS_SUNVOX_SDK}/docs/license/libflac.txt" "Tremor|${PROTEUS_SUNVOX_SDK}/docs/license/tremor.txt"
    "raymath (adapted)|third_party/raymath/LICENSE" "jsmn|third_party/jsmn/LICENSE" "stb|third_party/stb/LICENSE"
    "sdefl|third_party/sdefl/LICENSE" "Emscripten|${emscripten}/LICENSE"
    "musl|${emscripten}/system/lib/libc/musl/COPYRIGHT")
  string(REPLACE "|" ";" entry "${entry}")
  list(GET entry 0 name)
  list(GET entry 1 path)
  file(READ ${path} text)
  string(APPEND licenses "==== ${name} ====\n\n${text}\n\n")
endforeach()
file(CONFIGURE OUTPUT ${PROJECT_BINARY_DIR}/licenses.txt CONTENT "@licenses@" @ONLY)
