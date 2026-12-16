add_library(proteus_worldgen STATIC terrain_field.c terrain_field.h terrain_mesh.c terrain_mesh.h)
target_include_directories(proteus_worldgen PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_compile_options(proteus_worldgen PRIVATE ${PROTEUS_WARNINGS})
