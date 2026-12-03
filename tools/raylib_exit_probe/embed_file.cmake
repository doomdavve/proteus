file(READ "${INPUT}" hex_data HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1, " c_bytes "${hex_data}")
file(WRITE "${OUTPUT}"
    "#ifndef PROBE_SDL_GPU_MSL_H\n"
    "#define PROBE_SDL_GPU_MSL_H\n"
    "#include <stdint.h>\n"
    "static const uint8_t ${SYMBOL}[] = { ${c_bytes} };\n"
    "#endif\n")
