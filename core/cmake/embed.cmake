# Writes a C++ file holding a binary file's bytes (run by the build: cmake -P).
#   -DIN=<file> -DOUT=<file.cpp> -DNAME=<array name, in namespace vib>
file(READ "${IN}" hex HEX)
string(LENGTH "${hex}" digits)
math(EXPR bytes "${digits} / 2")
string(REGEX REPLACE "([0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f])" "\\1\n" hex "${hex}")
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," hex "${hex}")
get_filename_component(name "${IN}" NAME)
file(WRITE "${OUT}" "// Made by core/cmake/embed.cmake from ${name}. Do not edit.\n#include <cstddef>\n#include <cstdint>\nnamespace vib {\nextern const std::uint8_t ${NAME}[] = {\n${hex}};\nextern const std::size_t ${NAME}_size = ${bytes};\n}  // namespace vib\n")
