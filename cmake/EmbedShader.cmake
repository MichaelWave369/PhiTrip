file(READ "${INPUT}" HEX_SHADER HEX)
string(REGEX REPLACE "(..)" "0x\\1," BYTES "${HEX_SHADER}")
file(WRITE "${OUTPUT}" "#pragma once\n#include <cstdint>\nalignas(4) inline constexpr std::uint8_t ${SYMBOL}[] = { ${BYTES} };\n")
