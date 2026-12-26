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
  target_compile_options(prototype_${name} PRIVATE ${PROTEUS_WARNINGS})
  add_dependencies(prototype_${name} proteus_assets)
endforeach()
