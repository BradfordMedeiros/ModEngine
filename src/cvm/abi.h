#ifndef MODENGINE_CVM_ABI_H
#define MODENGINE_CVM_ABI_H

#include <cstdint>

namespace modengine::cvm {

constexpr std::int32_t printIntegerLine = 1;
constexpr std::int32_t printCharacter = 2;
constexpr std::int32_t printInteger = 3;
constexpr std::int32_t flushOutput = 4;

} // namespace modengine::cvm

#endif
