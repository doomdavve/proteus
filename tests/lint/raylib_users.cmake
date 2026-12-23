# RE5: configuring fails when a target outside this list links raylib, directly or through its two
# wrapper libraries. Remove a name when its target is ported or deleted; the list ends empty.
set(PROTEUS_RAYLIB_USERS
  proteus_render proteus_gpu
  boat_water_review gpu_fixture title_backdrop wake_objects_review validate_boat_environment
  cargo_sandbox music_audition music_am0_native wake_research wake_transport_basin)

function(proteus_check_raylib_users dir)
  get_property(targets DIRECTORY ${dir} PROPERTY BUILDSYSTEM_TARGETS)
  foreach(target IN LISTS targets)
    get_target_property(type ${target} TYPE)
    if(type STREQUAL "UTILITY" OR type STREQUAL "INTERFACE_LIBRARY" OR target MATCHES "^prototype_"
        OR target IN_LIST PROTEUS_RAYLIB_USERS)
      continue()
    endif()
    get_target_property(links ${target} LINK_LIBRARIES)
    foreach(library raylib proteus_render proteus_gpu)
      if(library IN_LIST links)
        message(FATAL_ERROR "${target} links ${library}. New raylib users are not allowed: link "
          "proteus_scene or proteus_gpu_sdl (docs/RAYLIB_EXIT_PLAN.md, RE5).")
      endif()
    endforeach()
  endforeach()
  get_property(children DIRECTORY ${dir} PROPERTY SUBDIRECTORIES)
  foreach(child IN LISTS children)
    if(NOT child MATCHES "/_deps/|raylib-src|sdl3-src|enet-src")
      proteus_check_raylib_users(${child})
    endif()
  endforeach()
endfunction()
proteus_check_raylib_users(${PROJECT_SOURCE_DIR})
