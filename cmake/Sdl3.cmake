# Trimmed static SDL 3.4.22 dependency for native desktop targets (RE1.4 / RE3.1b / RE3.5).
# Included only when NOT EMSCRIPTEN; offline builds can override FETCHCONTENT_SOURCE_DIR_SDL3.

set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)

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

FetchContent_Declare(
  SDL3
  URL https://codeload.github.com/libsdl-org/SDL/tar.gz/4efb4a0d95e8187a77f2574d197e6843e483c5bf
  URL_HASH SHA256=712c9ca459f1becf42fd141c5544f0ddb88050187430716049ea0c5d2cfb375e
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(SDL3)
# The packages ship this notice; the source directory may be an override.
configure_file(${sdl3_SOURCE_DIR}/LICENSE.txt ${CMAKE_BINARY_DIR}/sdl3-LICENSE.txt COPYONLY)

# Windows gets user32 from CMake's standard libraries, after raylib. Listing it on SDL3-static
# resolves CloseWindow from user32 before raylib and causes MSVC LNK2005; SDL3::SDL3-static is an
# ALIAS to SDL3-static, so updating SDL3-static's interface libraries covers both.
if(WIN32 AND TARGET SDL3-static)
  get_target_property(_sdl3_iface_libs SDL3-static INTERFACE_LINK_LIBRARIES)
  if(_sdl3_iface_libs)
    list(FILTER _sdl3_iface_libs EXCLUDE REGEX "^(\\$<LINK_ONLY:)?user32(\\.lib)?>?$")
    set_target_properties(SDL3-static PROPERTIES INTERFACE_LINK_LIBRARIES "${_sdl3_iface_libs}")
  endif()
endif()
