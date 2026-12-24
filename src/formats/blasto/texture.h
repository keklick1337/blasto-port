#pragma once

#include "formats/blasto/data_view.h"
#include "formats/common/status.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// Pictures: TIM files, and the textures embedded in models and levels (docs/FORMATS.md, "Textures").
namespace blasto::fmt {

// A PlayStation colour word: 5 bits red (low), green, blue, and the STP bit.
inline constexpr std::uint16_t kStpBit = 0x8000;

// Alpha of a converted texel, the same three classes as the engine's renderer uses.
inline constexpr std::uint8_t kAlphaHole = 0;           // colour word 0x0000: not drawn
inline constexpr std::uint8_t kAlphaTranslucent = 128;  // STP bit: blends when the polygon is semi-transparent
inline constexpr std::uint8_t kAlphaSolid = 255;        // always drawn as it is

struct Texture {
    std::string name;         // the file name without extension, or the name in the level's texture list
    std::uint16_t width = 0;  // texels
    std::uint16_t height = 0;
    std::uint8_t bits = 0;                             // 4, 8 or 16 per texel
    std::vector<std::uint8_t> indices;                 // 4 and 8 bits: width * height palette indices
    std::vector<std::vector<std::uint16_t>> palettes;  // 4 and 8 bits: one or more
    std::vector<std::uint16_t> direct;                 // 16 bits: width * height colour words
    // TIM files only: where the file says it goes in video memory (16-bit words). Zero for both means "anywhere";
    // the game then finds a place itself.
    std::uint16_t vram_x = 0;
    std::uint16_t vram_y = 0;

    // The colour word of a texel. An index past the end of a short palette reads as 0 (a hole).
    std::uint16_t texel(std::uint32_t x, std::uint32_t y, std::size_t palette = 0) const;
};

// Which alpha classes a texture shows.
struct TextureClasses {
    bool holes = false;
    bool translucent = false;
    bool solid = false;
};

TextureClasses classify(const Texture& texture, std::size_t palette = 0);

// R, G, B, A of one colour word. Five bits expand by repeating the top bits. Translucent black (0x8000) is black.
struct Rgba8 {
    std::uint8_t r, g, b, a;
};
Rgba8 to_rgba(std::uint16_t word);

// width * height * 4 bytes. A hole takes the colour of its neighbours so that filtering draws no dark edge.
std::vector<std::uint8_t> to_rgba8(const Texture& texture, std::size_t palette = 0);

// The name of a level's texture as a file name: lower case, and '_' for characters that file systems refuse
// ("pix/tele" -> "pix_tele"; the names are the last 8 characters of the artists' paths).
std::string texture_file_name(std::string_view name);

sh::Result<Texture> parse_tim_texture(Bytes file, std::string name);

// The texture block of a model file or of a level cell: 12-byte descriptors, each with an offset to packed texels and
// the palette after them.
struct EmbeddedTextureHeader {
    std::int16_t width = 0;
    std::int16_t height = 0;
    std::int16_t bits = 0;
    std::int16_t name_index = 0;  // in the level's texture list; meaningless in stand-alone models
    std::int32_t offset = 0;      // of the texels; what it counts from depends on the file
};
inline constexpr std::int64_t kEmbeddedTextureHeaderBytes = 12;

EmbeddedTextureHeader read_embedded_header(const DataView& view, std::int64_t at);

// `palette_words` is the stored palette size: it differs between the formats. Fails on a size of 0, an unknown depth
// or data outside the file. `end` receives the offset after the palette.
sh::Result<Texture> read_embedded_texture(const DataView& view, const EmbeddedTextureHeader& header,
                                          std::int64_t texels_at, std::size_t palette_words, std::int64_t* end);

}  // namespace blasto::fmt
