#include "formats/common/real_number.h"

#include <charconv>
#include <system_error>

#if defined(__APPLE__) || defined(__ANDROID__)
#include <cerrno>
#include <clocale>
#include <cstdlib>
#include <string>
#endif
#ifdef __APPLE__
#include <xlocale.h>
#endif

namespace sh {

namespace {

#if defined(__APPLE__) || defined(__ANDROID__)
// Apple's libc++ has from_chars for floating point only from macOS 26, the NDK's not at all. strtod_l in the C locale
// rounds to nearest the same way, but takes spaces, a plus, hexadecimal numbers and names that from_chars does not.
template <class T, class Convert>
bool parse(std::string_view text, T& out, Convert convert) {
    const std::size_t digits = text.starts_with('-') ? 1 : 0;
    if (digits >= text.size() || !((text[digits] >= '0' && text[digits] <= '9') || text[digits] == '.')) return false;
    if (text.find_first_of("xX") != std::string_view::npos) return false;
    static const locale_t c_locale = newlocale(LC_ALL_MASK, "C", nullptr);
    const std::string copy(text);
    char* end = nullptr;
    errno = 0;
    const T value = convert(copy.c_str(), &end, c_locale);
    if (end != copy.c_str() + copy.size()) return false;
    if (errno != ERANGE) out = value;
    return true;
}
#else
template <class T>
bool parse(std::string_view text, T& out) {
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), out);
    return end == text.data() + text.size() && !text.empty() &&
           (error == std::errc() || error == std::errc::result_out_of_range);
}
#endif

}  // namespace

#if defined(__APPLE__) || defined(__ANDROID__)
bool parse_real(std::string_view text, double& out) { return parse(text, out, strtod_l); }
bool parse_real(std::string_view text, float& out) { return parse(text, out, strtof_l); }
#else
bool parse_real(std::string_view text, double& out) { return parse(text, out); }
bool parse_real(std::string_view text, float& out) { return parse(text, out); }
#endif

}  // namespace sh
