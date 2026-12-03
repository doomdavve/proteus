# Mandatory SunVox runtime; SDK resolution is shared in cmake/SunVox.cmake.
add_library(proteus_music_voice STATIC boat_music_voice.c boat_music_voice.h)
target_include_directories(proteus_music_voice PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(proteus_music_voice PUBLIC proteus_plugin_data)
target_compile_options(proteus_music_voice PRIVATE ${PROTEUS_WARNINGS})
if(NOT APPLE AND NOT MSVC)
  target_link_libraries(proteus_music_voice PRIVATE m)
endif()

if(EMSCRIPTEN)
  add_library(proteus_music_runtime STATIC
    boat_music_engine.c boat_music_engine.h
    boat_music_sunvox_common.c boat_music_sunvox_graph_web.c boat_music_sunvox_graph.h)
  target_include_directories(proteus_music_runtime PUBLIC ${PROJECT_SOURCE_DIR}/src)
  target_link_libraries(proteus_music_runtime PUBLIC proteus_music_voice proteus_music_package)
else()
  add_library(proteus_music_runtime STATIC
    boat_music_engine.c boat_music_engine.h
    boat_music_sunvox_common.c boat_music_sunvox_graph.c boat_music_sunvox_graph.h)
  target_include_directories(proteus_music_runtime PUBLIC ${PROJECT_SOURCE_DIR}/src)
  target_include_directories(proteus_music_runtime SYSTEM PRIVATE "${PROTEUS_SUNVOX_SDK}/headers")
  target_link_libraries(proteus_music_runtime PUBLIC proteus_music_voice proteus_music_package
    PRIVATE Threads::Threads ${CMAKE_DL_LIBS})
  # Windows gets user32 from CMake's standard libraries, after raylib. Listing it here
  # resolves CloseWindow from user32 before raylib and causes an MSVC duplicate symbol.
  if(NOT WIN32 AND NOT APPLE AND NOT MSVC)
    target_link_libraries(proteus_music_runtime PRIVATE m)
  endif()
  set_property(TARGET proteus_music_runtime PROPERTY PROTEUS_SUNVOX_LIBRARY "${PROTEUS_SUNVOX_LIBRARY}")
endif()
target_compile_options(proteus_music_runtime PRIVATE ${PROTEUS_WARNINGS})
