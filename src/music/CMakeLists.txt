# Mandatory SunVox runtime; SDK resolution is shared in cmake/SunVox.cmake.
add_library(proteus_music_voice STATIC boat_music_voice.c boat_music_voice.h)
target_include_directories(proteus_music_voice PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(proteus_music_voice PUBLIC proteus_plugin_data)
target_compile_options(proteus_music_voice PRIVATE ${PROTEUS_WARNINGS})
if(NOT APPLE AND NOT MSVC)
  target_link_libraries(proteus_music_voice PRIVATE m)
endif()

add_library(proteus_music_runtime STATIC
  boat_music_engine.c boat_music_engine.h
  boat_music_sunvox_common.c boat_music_sunvox_graph.c boat_music_sunvox_graph.h)
target_include_directories(proteus_music_runtime PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_include_directories(proteus_music_runtime SYSTEM PRIVATE "${PROTEUS_SUNVOX_SDK}/headers")
target_link_libraries(proteus_music_runtime PUBLIC proteus_music_voice proteus_music_package
  PRIVATE Threads::Threads ${CMAKE_DL_LIBS})
if(NOT WIN32 AND NOT APPLE AND NOT MSVC)
  target_link_libraries(proteus_music_runtime PRIVATE m)
endif()
if(EMSCRIPTEN)
  # The SDK's Wasm library is a program of its own, which the page loads.
  target_sources(proteus_music_runtime PRIVATE boat_music_sunvox_web.c)
  target_compile_definitions(proteus_music_runtime PRIVATE SUNVOX_STATIC_LIB=1)
endif()
set_property(TARGET proteus_music_runtime PROPERTY PROTEUS_SUNVOX_LIBRARY "${PROTEUS_SUNVOX_LIBRARY}")
target_compile_options(proteus_music_runtime PRIVATE ${PROTEUS_WARNINGS})
