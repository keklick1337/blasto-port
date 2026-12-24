// Text to a floating point number, whatever the C locale: std::from_chars where the standard library has it for them.
#pragma once

#include <string_view>

namespace sh {

// All of `text` has to be the number (no space, no '+'). A value out of range is accepted and leaves `out` as it was.
bool parse_real(std::string_view text, double& out);
bool parse_real(std::string_view text, float& out);

}  // namespace sh
