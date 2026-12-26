# Prototypes: one throwaway program per prototypes/NAME/ directory (see README.md).
# Targets are prototype_NAME, native only and left out of the default build and CI, so a broken
# prototype cannot fail either. There is deliberately no per-prototype CMakeLists.txt.
file(GLOB proteus_prototype_dirs LIST_DIRECTORIES true CONFIGURE_DEPENDS
  ${CMAKE_CURRENT_SOURCE_DIR}/*)
foreach(dir ${proteus_prototype_dirs})
  if(NOT IS_DIRECTORY ${dir})
    continue()
  endif()
  get_filename_component(name ${dir} NAME)
  file(GLOB sources CONFIGURE_DEPENDS ${dir}/*.c)
  if(NOT sources OR NOT name MATCHES "^[a-z][a-z0-9_]*$")
    continue()
  endif()
  add_executable(prototype_${name} EXCLUDE_FROM_ALL ${sources})
  target_include_directories(prototype_${name} PRIVATE ${PROJECT_SOURCE_DIR}
    ${PROJECT_SOURCE_DIR}/src ${PROJECT_SOURCE_DIR}/apps)
  target_link_libraries(prototype_${name} PRIVATE proteus_review_sdl_host proteus_boat_session
    proteus_sdl_audio proteus_boat_audio proteus_host_clock)
  if(name STREQUAL "marine_voice")
    set(PROTEUS_FLITE_DIR "${CMAKE_BINARY_DIR}/flite-install" CACHE PATH
      "Optional built CMU Flite prefix for marine_voice")
    if(EXISTS "${PROTEUS_FLITE_DIR}/include/flite/flite.h")
      target_compile_definitions(prototype_${name} PRIVATE PROTEUS_HAS_FLITE=1)
      target_include_directories(prototype_${name} SYSTEM PRIVATE
        "${PROTEUS_FLITE_DIR}/include/flite")
      target_link_libraries(prototype_${name} PRIVATE
        "${PROTEUS_FLITE_DIR}/lib/libflite_cmu_us_kal16.a"
        "${PROTEUS_FLITE_DIR}/lib/libflite_cmu_us_kal.a"
        "${PROTEUS_FLITE_DIR}/lib/libflite_cmu_us_rms.a"
        "${PROTEUS_FLITE_DIR}/lib/libflite_cmu_us_slt.a"
        "${PROTEUS_FLITE_DIR}/lib/libflite_cmu_us_awb.a"
        "${PROTEUS_FLITE_DIR}/lib/libflite_cmulex.a"
        "${PROTEUS_FLITE_DIR}/lib/libflite_usenglish.a"
        "${PROTEUS_FLITE_DIR}/lib/libflite.a")
    endif()
  endif()
  target_compile_options(prototype_${name} PRIVATE ${PROTEUS_WARNINGS})
  add_dependencies(prototype_${name} proteus_assets)
endforeach()
