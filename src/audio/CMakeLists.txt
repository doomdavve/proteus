# Engine, water and effects synthesis. No raylib, SDL or device; xm_audio.c stays with the dance
# study until RE4.3b.
add_library(proteus_boat_audio STATIC boat_audio.c boat_audio.h)
target_include_directories(proteus_boat_audio PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_compile_options(proteus_boat_audio PRIVATE ${PROTEUS_WARNINGS})
if(UNIX)
  target_link_libraries(proteus_boat_audio PUBLIC m)
endif()
