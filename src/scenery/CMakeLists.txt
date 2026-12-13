# Scenery packs: each mapped location's whole bake (assets/geometry/<location>/scenery.bin), loaded
# at run time for presentation. The core keeps only the compiled water, so it never reads them.
add_library(proteus_boat_scenery STATIC boat_scenery.c boat_scenery.h boat_world_check.c boat_world_check.h
  boat_world_pack.c boat_world_pack.h boat_inflate.c boat_inflate.h boat_sha256.c boat_sha256.h
  building_windows.c building_windows.h
  boat_water_atlas.c boat_water_atlas.h boat_ambient.c boat_ambient.h)
target_link_libraries(proteus_boat_scenery PUBLIC proteus_boat_core)
# Temporary RE2.2 link for raylib's private sinflate; removed in RE2.3 when switched to boat_inflate.
target_link_libraries(proteus_boat_scenery PRIVATE raylib)
# Validators and review tools load the packs from the source tree (tests/support/boat_test_scenery.h).
target_compile_definitions(proteus_boat_scenery INTERFACE PROTEUS_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
target_compile_options(proteus_boat_scenery PRIVATE ${PROTEUS_WARNINGS})
# Integer code every byte of a world pack passes through.
if(PROTEUS_OPTIMIZE_TESTS)
  set_source_files_properties(boat_inflate.c boat_sha256.c PROPERTIES COMPILE_OPTIONS
    "$<$<AND:$<CONFIG:Debug>,$<C_COMPILER_ID:AppleClang,Clang,GNU>>:-O2>")
endif()
