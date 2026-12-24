#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>

namespace oracle {

using u8 = uint8_t;
using s8 = int8_t;
using u16 = uint16_t;
using s16 = int16_t;
using u32 = uint32_t;
using s32 = int32_t;
using u64 = uint64_t;
using s64 = int64_t;

constexpr u32 kRamSize = 0x200000;
constexpr u32 kScratchSize = 0x400;

// A fault of the interpreted program (bad address, trap, unknown instruction) or a limit that was exceeded. The message
// carries the symbolized backtrace.
struct Trap : std::runtime_error {
    explicit Trap(const std::string& what) : std::runtime_error(what) {}
};

}  // namespace oracle
