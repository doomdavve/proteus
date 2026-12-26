# Flite 2.2 has an autotools build. Compile the kal8 subset directly to keep the
# project's toolchain, avoid a second build system and disable sockets and devices.
FetchContent_Declare(flite
  URL https://codeload.github.com/festvox/flite/tar.gz/refs/tags/v2.2
  URL_HASH SHA256=ab1555fe5adc3f99f1d4a1a0eb1596d329fd6d74f1464a0097c81f53c0cf9e5c)
FetchContent_MakeAvailable(flite)
configure_file("${flite_SOURCE_DIR}/COPYING" "${PROJECT_BINARY_DIR}/flite-LICENSE.txt" COPYONLY)

set(flite_sources)
foreach(dir cg hrg lexicon regex speech stats synth wavesynth utils)
  file(GLOB files "${flite_SOURCE_DIR}/src/${dir}/*.c")
  list(APPEND flite_sources ${files})
endforeach()
list(FILTER flite_sources EXCLUDE REGEX "/cst_(file_(palmos|wince)|mmap_.*)\\.c$")
file(GLOB flite_voice "${flite_SOURCE_DIR}/lang/cmu_us_kal/*.c"
                      "${flite_SOURCE_DIR}/lang/usenglish/*.c")
add_library(proteus_flite STATIC ${flite_sources} ${flite_voice})
foreach(unit src/utils/cst_mmap_posix src/audio/audio src/audio/au_none
    src/audio/au_streaming src/audio/auclient src/audio/auserver
    lang/cmulex/cmu_lex lang/cmulex/cmu_lex_data lang/cmulex/cmu_lex_entries
    lang/cmulex/cmu_lts_model lang/cmulex/cmu_lts_rules lang/cmulex/cmu_postlex)
  target_sources(proteus_flite PRIVATE "${flite_SOURCE_DIR}/${unit}.c")
endforeach()
target_include_directories(proteus_flite SYSTEM PUBLIC "${flite_SOURCE_DIR}/include"
  PRIVATE "${flite_SOURCE_DIR}/lang/cmulex" "${flite_SOURCE_DIR}/lang/usenglish")
target_compile_definitions(proteus_flite PRIVATE CST_AUDIO_NONE CST_NO_SOCKETS)
set_target_properties(proteus_flite PROPERTIES C_EXTENSIONS ON)
target_compile_options(proteus_flite PRIVATE
  $<$<C_COMPILER_ID:AppleClang,Clang,GNU>:-w>)
target_link_libraries(proteus_flite PUBLIC m)
