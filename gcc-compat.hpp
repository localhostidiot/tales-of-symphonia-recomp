#pragma once
#include <cstdint>
#if defined(__GNUC__) && !defined(__clang__)
static inline std::uint32_t rotate32_gcc(std::uint32_t word, unsigned shift) {
    return (word << (shift & 31u)) | (word >> ((0u - shift) & 31u));
}
#define __builtin_rotateleft32 rotate32_gcc
#endif
