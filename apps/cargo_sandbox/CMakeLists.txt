# The working-harbour sandbox.

if(NOT EMSCRIPTEN)
  add_executable(cargo_sandbox cargo_sandbox.c)
  target_link_libraries(cargo_sandbox PRIVATE proteus_scene proteus_image proteus_plugin_catalog proteus_work_session
    proteus_work_save proteus_sandbox_save proteus_file)
  add_dependencies(cargo_sandbox proteus_assets)
  target_compile_options(cargo_sandbox PRIVATE ${PROTEUS_WARNINGS})
endif()
