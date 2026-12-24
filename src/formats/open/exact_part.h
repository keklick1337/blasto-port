#pragma once

#include "formats/blasto/data_view.h"

#include <cstdint>
#include <vector>

// glTF has no place for some numbers of the game (which cell a polygon lies in, its rounded normal, packed animation
// frames), and other programs would not keep them true. They are the first bytes of the .glb's binary chunk, named by
// nothing else in the file and guarded by a sum over all the rest: as soon as another program has written the file they
// are ignored, and the numbers are computed (docs/FORMATS.md, "Exact numbers").
namespace blasto::open {

// Little-endian numbers one after another.
class ByteWriter {
public:
    void u8(std::uint8_t v) { bytes_.push_back(v); }
    void u16(std::uint16_t v) { u8(static_cast<std::uint8_t>(v)), u8(static_cast<std::uint8_t>(v >> 8)); }
    void i16(std::int16_t v) { u16(static_cast<std::uint16_t>(v)); }
    void u32(std::uint32_t v) { u16(static_cast<std::uint16_t>(v)), u16(static_cast<std::uint16_t>(v >> 16)); }
    void i32(std::int32_t v) { u32(static_cast<std::uint32_t>(v)); }
    void bytes(fmt::Bytes data) { bytes_.insert(bytes_.end(), data.begin(), data.end()); }
    std::vector<std::uint8_t> take() { return std::move(bytes_); }

private:
    std::vector<std::uint8_t> bytes_;
};

// The first blob of a gltf::Document: room for the sums, then `numbers`.
std::vector<std::uint8_t> exact_blob(std::vector<std::uint8_t> numbers);
// Writes the sums into the finished file.
void seal(std::vector<std::uint8_t>& glb);
// The numbers of a file that is as seal() left it, up to the end of the binary chunk; empty for any other.
fmt::Bytes exact_numbers(fmt::Bytes glb);

}  // namespace blasto::open
