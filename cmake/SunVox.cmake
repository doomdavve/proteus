# Shared mandatory SDK dependency. An empty override means the checksum-pinned download.
set(PROTEUS_SUNVOX_SDK "" CACHE PATH "Extracted SunVox 2.1.4d SDK root (empty: download pinned SDK)")
if(NOT PROTEUS_SUNVOX_SDK)
  FetchContent_Declare(proteus_sunvox
    URL https://warmplace.ru/soft/sunvox/sunvox_lib-2.1.4d.zip
    URL_HASH SHA256=abe851de9d65a10e06673bf33257154591a2ff63ad2bb298488a5941cc5f4057
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    TIMEOUT 120
    INACTIVITY_TIMEOUT 30
    SOURCE_SUBDIR proteus-no-cmake-project)
  FetchContent_MakeAvailable(proteus_sunvox)
  # CMake removes the archive's single outer sunvox_lib directory.
  set(PROTEUS_SUNVOX_SDK "${proteus_sunvox_SOURCE_DIR}/sunvox_lib")
else()
  get_filename_component(PROTEUS_SUNVOX_SDK "${PROTEUS_SUNVOX_SDK}" ABSOLUTE)
endif()

set(_sunvox_required headers/sunvox.h
  docs/license/LICENSE.txt docs/license/libflac.txt docs/license/sundog.txt docs/license/tremor.txt)
if(EMSCRIPTEN)
  list(APPEND _sunvox_required js/lib/sunvox.js js/lib/sunvox.wasm js/lib/sunvox_lib_loader.js)
else()
  if(APPLE)
    if(CMAKE_OSX_ARCHITECTURES MATCHES ";")
      message(FATAL_ERROR "SunVox requires a single-architecture macOS build")
    endif()
    if(CMAKE_OSX_ARCHITECTURES)
      set(_sunvox_arch "${CMAKE_OSX_ARCHITECTURES}")
    else()
      set(_sunvox_arch "${CMAKE_SYSTEM_PROCESSOR}")
    endif()
    if(_sunvox_arch MATCHES "^(arm64|aarch64)$")
      set(_sunvox_native macos/lib_arm64/sunvox.dylib)
    elseif(_sunvox_arch MATCHES "^(x86_64|AMD64)$")
      set(_sunvox_native macos/lib_x86_64/sunvox.dylib)
    endif()
  elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm64|aarch64)$")
      set(_sunvox_native linux/lib_arm64/sunvox.so)
    elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$")
      set(_sunvox_native linux/lib_x86_64/sunvox.so)
    endif()
  elseif(WIN32)
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(ARM64|arm64|aarch64)$"
        OR CMAKE_GENERATOR_PLATFORM MATCHES "^[Aa][Rr][Mm]64$")
      message(FATAL_ERROR "The pinned SunVox SDK has no Windows ARM64 runtime")
    elseif(CMAKE_SIZEOF_VOID_P EQUAL 8)
      set(_sunvox_native windows/lib_x86_64/sunvox.dll)
    else()
      set(_sunvox_native windows/lib_x86/sunvox.dll)
    endif()
  endif()
  if(NOT _sunvox_native)
    message(FATAL_ERROR "No pinned SunVox runtime for ${CMAKE_SYSTEM_NAME}/${CMAKE_SYSTEM_PROCESSOR}")
  endif()
  set(PROTEUS_SUNVOX_LIBRARY "${PROTEUS_SUNVOX_SDK}/${_sunvox_native}")
  list(APPEND _sunvox_required "${_sunvox_native}")
endif()
foreach(_file IN LISTS _sunvox_required)
  if(NOT EXISTS "${PROTEUS_SUNVOX_SDK}/${_file}")
    message(FATAL_ERROR "Missing SunVox SDK file: ${PROTEUS_SUNVOX_SDK}/${_file}. Set PROTEUS_SUNVOX_SDK to an extracted 2.1.4d SDK root, or leave it empty for the pinned download.")
  endif()
endforeach()
message(STATUS "SunVox 2.1.4d SDK: ${PROTEUS_SUNVOX_SDK}")
# Packagers can find the resolved SDK without interpreting the CMake cache's empty override.
file(WRITE "${PROJECT_BINARY_DIR}/sunvox-sdk-path.txt" "${PROTEUS_SUNVOX_SDK}\n")

function(proteus_stage_sunvox target)
  target_compile_definitions(${target} PRIVATE PROTEUS_SUNVOX_LIBRARY="${PROTEUS_SUNVOX_LIBRARY}")
  add_custom_command(TARGET ${target} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${PROTEUS_SUNVOX_LIBRARY}"
      "$<TARGET_FILE_DIR:${target}>"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROTEUS_SUNVOX_SDK}/docs/license"
      "$<TARGET_FILE_DIR:${target}>/sunvox-license"
    VERBATIM)
endfunction()
