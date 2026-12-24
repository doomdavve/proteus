# Trimmed static SDL dependency, the same revision for native and browser builds. It is a commit of
# SDL's main branch, newer than the 3.5.2 preview, because 3.4 has no WebGPU backend. Move it to
# 3.6.0 once that is released (docs/BROWSER_CLIENT_PLAN.md).
# Offline builds can override FETCHCONTENT_SOURCE_DIR_SDL3.

set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)

set(SDL_GPU_OPENXR OFF CACHE BOOL "" FORCE)
set(SDL_VIDEO ON CACHE BOOL "" FORCE)
set(SDL_GPU ON CACHE BOOL "" FORCE)

# Core Audio, WASAPI (DirectSound as its fallback) and PipeWire, PulseAudio or ALSA, which are loaded
# at run time; the dummy driver serves tests.
set(SDL_AUDIO ON CACHE BOOL "" FORCE)
set(SDL_DISKAUDIO OFF CACHE BOOL "" FORCE)
set(SDL_JACK OFF CACHE BOOL "" FORCE)
set(SDL_SNDIO OFF CACHE BOOL "" FORCE)
set(SDL_OSS OFF CACHE BOOL "" FORCE)

# SDL_JOYSTICK stays off because the game reads no gamepads. X11 screensaver/xtest, D-Bus, IBus, udev, io_uring, hidapi and power aren't needed.
set(SDL_JOYSTICK OFF CACHE BOOL "" FORCE)
set(SDL_HIDAPI OFF CACHE BOOL "" FORCE)
set(SDL_POWER OFF CACHE BOOL "" FORCE)
set(SDL_X11_XSCRNSAVER OFF CACHE BOOL "" FORCE)
set(SDL_X11_XTEST OFF CACHE BOOL "" FORCE)
set(SDL_DBUS OFF CACHE BOOL "" FORCE)
set(SDL_IBUS OFF CACHE BOOL "" FORCE)
set(SDL_LIBUDEV OFF CACHE BOOL "" FORCE)
set(SDL_LIBURING OFF CACHE BOOL "" FORCE)

set(SDL_RENDER OFF CACHE BOOL "" FORCE)
set(SDL_CAMERA OFF CACHE BOOL "" FORCE)
set(SDL_DIALOG OFF CACHE BOOL "" FORCE)
set(SDL_TRAY OFF CACHE BOOL "" FORCE)
set(SDL_HAPTIC OFF CACHE BOOL "" FORCE)
set(SDL_SENSOR OFF CACHE BOOL "" FORCE)

# WebGPU is for the browser only; native builds use Metal, Direct3D 12 or Vulkan.
if(EMSCRIPTEN)
  set(SDL_WEBGPU ON CACHE BOOL "" FORCE)
else()
  set(SDL_WEBGPU OFF CACHE BOOL "" FORCE)
endif()

FetchContent_Declare(
  SDL3
  URL https://codeload.github.com/libsdl-org/SDL/tar.gz/1c9049e0e89b8492e4d90af4fe588eef1250c393
  URL_HASH SHA256=2d224b0e1bb2b09c965b927c71526d532933593cf563a135b3bd6e87f0d634fa
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(SDL3)
if(APPLE)
  # SDL's mouse code uses this framework, but SDL links it only with joysticks on.
  target_link_libraries(SDL3-static INTERFACE "-framework GameController")
endif()
if(EMSCRIPTEN)
  # SDL's EM_ASM blocks need GNU C; the project itself stays strict C17.
  set_target_properties(SDL3-static PROPERTIES C_EXTENSIONS ON)
endif()
# The packages ship this notice; the source directory may be an override.
configure_file(${sdl3_SOURCE_DIR}/LICENSE.txt ${CMAKE_BINARY_DIR}/sdl3-LICENSE.txt COPYONLY)
