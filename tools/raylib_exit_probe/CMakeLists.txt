cmake_minimum_required(VERSION 3.24)
project(raylib_exit_probe LANGUAGES C)
include(FetchContent)
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
if(APPLE)
    enable_language(OBJC)
    set(CMAKE_OBJC_STANDARD 17)
elseif(NOT EMSCRIPTEN)
    message(FATAL_ERROR "The RE1.3 proof targets native macOS Metal and Emscripten WebGL2.")
endif()

option(PROBE_ENABLE_SOKOL "Build Sokol-backed probes (probe_sokol, probe_sdl)" ON)
option(PROBE_ENABLE_SDL_GPU "Build native SDL_GPU probe (probe_sdl_gpu)" ${APPLE})

set(SDL_STATIC ON CACHE BOOL "")
set(SDL_SHARED OFF CACHE BOOL "")
set(SDL_TEST_LIBRARY OFF CACHE BOOL "")
FetchContent_Declare(SDL3
    URL https://codeload.github.com/libsdl-org/SDL/tar.gz/4efb4a0d95e8187a77f2574d197e6843e483c5bf
    URL_HASH SHA256=712c9ca459f1becf42fd141c5544f0ddb88050187430716049ea0c5d2cfb375e)
FetchContent_MakeAvailable(SDL3)

if(PROBE_ENABLE_SOKOL)
    FetchContent_Declare(sokol
        URL https://codeload.github.com/floooh/sokol/tar.gz/3201beb2134c43bc9d1b4f65fe98d1174c3bc17a
        URL_HASH SHA256=a2219c5993998a95236d2e03735e9321c6d8657cadfe212b86489511ccd305e2)
    FetchContent_MakeAvailable(sokol)

    set(SOKOL_SHDC "" CACHE FILEPATH "Host sokol-shdc from tools-bin 4f5b2796806875dcf0a5a5dfa9f9dab462726a5e")
    if(NOT EXISTS "${SOKOL_SHDC}")
        message(FATAL_ERROR "Set SOKOL_SHDC to the pinned host executable (see RAYLIB_EXIT_CANDIDATES.md)")
    endif()
    if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin" AND CMAKE_HOST_SYSTEM_PROCESSOR MATCHES "arm64|aarch64")
        file(SHA256 "${SOKOL_SHDC}" shdc_digest)
        if(NOT shdc_digest STREQUAL "54b98765886f4abd3bb86ffcf8c75c5073073a7fb009e7f693fb2f4d9ce3baa6")
            message(FATAL_ERROR "Unexpected arm64 macOS sokol-shdc digest")
        endif()
    endif()
    add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/probe.glsl.h"
        COMMAND "${SOKOL_SHDC}" -i "${CMAKE_CURRENT_SOURCE_DIR}/probe.glsl"
            -o "${CMAKE_CURRENT_BINARY_DIR}/probe.glsl.h" -f sokol -l metal_macos:glsl300es
            --ifdef --no-log-cmdline
        DEPENDS probe.glsl "${SOKOL_SHDC}" VERBATIM)
    add_custom_target(probe_shader DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/probe.glsl.h")
    foreach(host IN ITEMS sokol sdl)
        set(target "probe_${host}")
        add_executable(${target} "host_${host}.c" probe.c)
        add_dependencies(${target} probe_shader)
        target_include_directories(${target} PRIVATE
            "${CMAKE_CURRENT_BINARY_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/../..")
        target_include_directories(${target} SYSTEM PRIVATE "${sokol_SOURCE_DIR}")
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
        target_compile_definitions(${target} PRIVATE PROBE_HOST="${host}")
        if(host STREQUAL "sdl")
            target_link_libraries(${target} PRIVATE SDL3::SDL3-static)
        endif()
        if(APPLE)
            set_source_files_properties("host_${host}.c" probe.c PROPERTIES LANGUAGE OBJC)
            target_compile_definitions(${target} PRIVATE SOKOL_METAL)
            target_compile_options(${target} PRIVATE -fobjc-arc)
            target_link_libraries(${target} PRIVATE "-framework Cocoa" "-framework QuartzCore"
                "-framework Metal" "-framework IOKit" "-framework CoreVideo")
        endif()
        if(EMSCRIPTEN)
            target_sources(${target} PRIVATE probe_web.c)
            target_compile_definitions(${target} PRIVATE SOKOL_GLES3)
            target_link_options(${target} PRIVATE -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2
                -sALLOW_MEMORY_GROWTH=1 "SHELL:--shell-file ${CMAKE_CURRENT_SOURCE_DIR}/shell.html")
            set_target_properties(${target} PROPERTIES SUFFIX ".html")
        endif()
    endforeach()
endif()

if(PROBE_ENABLE_SDL_GPU)
    if(NOT APPLE)
        message(FATAL_ERROR "The RE1.3b SDL_GPU proof currently targets native macOS Metal.")
    endif()
    add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/probe_sdl_gpu_msl.h"
        COMMAND "${CMAKE_COMMAND}"
            "-DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/probe_sdl_gpu.metal"
            "-DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/probe_sdl_gpu_msl.h"
            "-DSYMBOL=probe_sdl_gpu_msl"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/embed_file.cmake"
        DEPENDS probe_sdl_gpu.metal embed_file.cmake VERBATIM)
    add_custom_target(probe_sdl_gpu_shader
        DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/probe_sdl_gpu_msl.h")
    add_executable(probe_sdl_gpu host_sdl_gpu.c)
    add_dependencies(probe_sdl_gpu probe_sdl_gpu_shader)
    target_include_directories(probe_sdl_gpu PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
    target_compile_options(probe_sdl_gpu PRIVATE -Wall -Wextra -Wpedantic)
    target_link_libraries(probe_sdl_gpu PRIVATE SDL3::SDL3-static)
endif()
