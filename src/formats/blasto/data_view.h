#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace blasto::fmt {

using Bytes = std::span<const std::uint8_t>;

// Little-endian reads with bounds checks over a file in memory. A read outside gives 0 and sets overrun(), so a parser
// reads a whole record and checks once. Offsets are 64-bit: sums of values from a file cannot wrap back inside.
class DataView {
public:
    explicit DataView(Bytes data) : data_(data) {}

    std::int64_t size() const { return static_cast<std::int64_t>(data_.size()); }
    bool overrun() const { return overrun_; }

    // True when [offset, offset + count) is inside; otherwise false, and overrun() from then on.
    bool has(std::int64_t offset, std::int64_t count) const {
        if (offset >= 0 && count >= 0 && offset <= size() && count <= size() - offset) {
            return true;
        }
        overrun_ = true;
        return false;
    }

    std::uint8_t u8(std::int64_t offset) const {
        return has(offset, 1) ? data_[static_cast<std::size_t>(offset)] : std::uint8_t{0};
    }
    std::int8_t i8(std::int64_t offset) const { return static_cast<std::int8_t>(u8(offset)); }
    std::uint16_t u16(std::int64_t offset) const {
        if (!has(offset, 2)) {
            return 0;
        }
        const auto* p = data_.data() + offset;
        return static_cast<std::uint16_t>(p[0] | p[1] << 8);
    }
    std::int16_t i16(std::int64_t offset) const { return static_cast<std::int16_t>(u16(offset)); }
    std::uint32_t u32(std::int64_t offset) const {
        if (!has(offset, 4)) {
            return 0;
        }
        const auto* p = data_.data() + offset;
        return static_cast<std::uint32_t>(p[0]) | static_cast<std::uint32_t>(p[1]) << 8 |
               static_cast<std::uint32_t>(p[2]) << 16 | static_cast<std::uint32_t>(p[3]) << 24;
    }
    std::int32_t i32(std::int64_t offset) const { return static_cast<std::int32_t>(u32(offset)); }

    // A name field: the characters before the first NUL, at most `length`.
    std::string text(std::int64_t offset, std::int64_t length) const {
        std::string out;
        if (has(offset, length)) {
            for (std::int64_t i = 0; i < length && data_[static_cast<std::size_t>(offset + i)] != 0; ++i) {
                out.push_back(static_cast<char>(data_[static_cast<std::size_t>(offset + i)]));
            }
        }
        return out;
    }

    Bytes slice(std::int64_t offset, std::int64_t count) const {
        return has(offset, count) ? data_.subspan(static_cast<std::size_t>(offset), static_cast<std::size_t>(count))
                                  : Bytes{};
    }

private:
    Bytes data_;
    mutable bool overrun_ = false;
};

}  // namespace blasto::fmt
