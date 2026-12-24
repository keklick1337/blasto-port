#pragma once

#include <functional>
#include <map>
#include <string>
#include <unordered_map>

#include "oracle.h"

namespace oracle {

// The replacements of the PsyQ library functions and of the BIOS.
struct Hle {
    using Handler = std::function<bool(Machine&)>;
    static void install(const std::map<std::string, u32>& names, std::unordered_map<u32, Handler>& out);
    static bool bios(Machine& m, u32 table);
};

}  // namespace oracle
