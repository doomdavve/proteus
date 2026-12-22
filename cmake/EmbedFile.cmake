file(READ "${INPUT}" hex_data HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1, " c_bytes "${hex_data}")
if(NOT DEFINED GUARD)
  string(TOUPPER "${SYMBOL}" GUARD)
  set(GUARD "PROTEUS_EMBED_${GUARD}_H")
endif()
file(WRITE "${OUTPUT}"
    "#ifndef ${GUARD}\n"
    "#define ${GUARD}\n"
    "#include <stdint.h>\n"
    "static const uint8_t ${SYMBOL}[] = { ${c_bytes} };\n"
    "#endif\n")
