#pragma once

#include "formats/common/status.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// convert/demos/*.json: the buttons of a demo, as [buttons, ticks] one after another (docs/FORMATS.md).
namespace blasto::open {

std::string write_key_demo(const std::vector<std::uint16_t>& buttons);  // of every tick, in the pad's bit order
sh::Result<std::vector<std::uint16_t>> read_key_demo(std::string_view json);

}  // namespace blasto::open
