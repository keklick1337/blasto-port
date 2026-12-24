#pragma once

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string_view>
#include <vector>

namespace blasto::test {

// Builds little-endian test files by offset; the file grows as needed.
class ByteWriter {
public:
    explicit ByteWriter(std::size_t size = 0) : bytes(size) {}

    ByteWriter& u8(std::size_t at, unsigned value) { return put(at, value, 1); }
    ByteWriter& u16(std::size_t at, unsigned value) { return put(at, value, 2); }
    ByteWriter& i16(std::size_t at, int value) { return put(at, static_cast<unsigned>(value), 2); }
    ByteWriter& i32(std::size_t at, std::int64_t value) { return put(at, static_cast<std::uint32_t>(value), 4); }
    ByteWriter& text(std::size_t at, std::string_view value) {
        for (std::size_t i = 0; i < value.size(); ++i) {
            u8(at + i, static_cast<unsigned char>(value[i]));
        }
        return *this;
    }
    ByteWriter& shorts(std::size_t at, std::initializer_list<int> values) {
        for (int value : values) {
            i16(at, value);
            at += 2;
        }
        return *this;
    }
    ByteWriter& raw(std::size_t at, std::initializer_list<unsigned> values) {
        for (unsigned value : values) {
            u8(at++, value);
        }
        return *this;
    }

    std::vector<std::uint8_t> bytes;

private:
    ByteWriter& put(std::size_t at, unsigned value, std::size_t count) {
        if (bytes.size() < at + count) {
            bytes.resize(at + count);
        }
        for (std::size_t i = 0; i < count; ++i) {
            bytes[at + i] = static_cast<std::uint8_t>(value >> (8 * i));
        }
        return *this;
    }
};

}  // namespace blasto::test
