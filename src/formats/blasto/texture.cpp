#include "formats/blasto/texture.h"

#include "formats/tim/tim_file.h"

#include <algorithm>
#include <array>

namespace blasto::fmt {
namespace {

std::vector<std::uint8_t> unpack_indices(Bytes packed, std::uint32_t width, std::uint32_t height, unsigned bits) {
    std::vector<std::uint8_t> out(static_cast<std::size_t>(width) * height);
    const std::size_t row_bytes = static_cast<std::size_t>(width) * bits / 8;
    for (std::uint32_t y = 0; y < height; ++y) {
        for (std::uint32_t x = 0; x < width; ++x) {
            const std::size_t at = y * row_bytes + (bits == 4 ? x / 2 : x);
            const std::uint8_t byte = packed[at];
            out[static_cast<std::size_t>(y) * width + x] =
                bits == 4 ? static_cast<std::uint8_t>(x % 2 == 0 ? byte & 15 : byte >> 4) : byte;
        }
    }
    return out;
}

std::uint8_t expand5(unsigned value) { return static_cast<std::uint8_t>(value << 3 | value >> 2); }

// Gives transparent texels the average colour of the visible texels around them, a few rings deep.
void bleed_colour(std::vector<std::uint8_t>& rgba, int width, int height) {
    constexpr int kRings = 4;
    std::vector<std::uint8_t> known(static_cast<std::size_t>(width) * height);
    bool any_hole = false;
    for (std::size_t i = 0; i < known.size(); ++i) {
        known[i] = rgba[i * 4 + 3] != kAlphaHole;
        any_hole = any_hole || !known[i];
    }
    if (!any_hole) {
        return;
    }
    for (int ring = 0; ring < kRings; ++ring) {
        const std::vector<std::uint8_t> before = known;
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const std::size_t at = static_cast<std::size_t>(y) * width + x;
                if (before[at]) {
                    continue;
                }
                std::array<int, 3> sum{};
                int count = 0;
                for (int dy = -1; dy <= 1; ++dy) {
                    for (int dx = -1; dx <= 1; ++dx) {
                        const int nx = x + dx;
                        const int ny = y + dy;
                        if (nx < 0 || ny < 0 || nx >= width || ny >= height) {
                            continue;
                        }
                        const std::size_t near = static_cast<std::size_t>(ny) * width + nx;
                        if (before[near]) {
                            for (std::size_t c = 0; c < 3; ++c) {
                                sum[c] += rgba[near * 4 + c];
                            }
                            ++count;
                        }
                    }
                }
                if (count > 0) {
                    for (std::size_t c = 0; c < 3; ++c) {
                        rgba[at * 4 + c] = static_cast<std::uint8_t>(sum[c] / count);
                    }
                    known[at] = 1;
                }
            }
        }
    }
}

}  // namespace

std::uint16_t Texture::texel(std::uint32_t x, std::uint32_t y, std::size_t palette) const {
    const std::size_t at = static_cast<std::size_t>(y) * width + x;
    if (bits == 16) {
        return direct[at];
    }
    const std::vector<std::uint16_t>& colours = palettes[palette];
    return indices[at] < colours.size() ? colours[indices[at]] : std::uint16_t{0};
}

TextureClasses classify(const Texture& texture, std::size_t palette) {
    TextureClasses classes;
    for (std::uint32_t y = 0; y < texture.height; ++y) {
        for (std::uint32_t x = 0; x < texture.width; ++x) {
            const std::uint16_t word = texture.texel(x, y, palette);
            (word == 0 ? classes.holes : (word & kStpBit) != 0 ? classes.translucent : classes.solid) = true;
        }
    }
    return classes;
}

Rgba8 to_rgba(std::uint16_t word) {
    return {expand5(word & 31u), expand5(word >> 5 & 31u), expand5(word >> 10 & 31u),
            word == 0               ? kAlphaHole
            : (word & kStpBit) != 0 ? kAlphaTranslucent
                                    : kAlphaSolid};
}

std::vector<std::uint8_t> to_rgba8(const Texture& texture, std::size_t palette) {
    std::vector<std::uint8_t> out;
    out.reserve(static_cast<std::size_t>(texture.width) * texture.height * 4);
    for (std::uint32_t y = 0; y < texture.height; ++y) {
        for (std::uint32_t x = 0; x < texture.width; ++x) {
            const Rgba8 colour = to_rgba(texture.texel(x, y, palette));
            out.insert(out.end(), {colour.r, colour.g, colour.b, colour.a});
        }
    }
    bleed_colour(out, texture.width, texture.height);
    return out;
}

std::string texture_file_name(std::string_view name) {
    std::string out;
    for (char c : name) {
        const bool letter = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '.';
        out.push_back(c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : letter ? c : '_');
    }
    return out;
}

sh::Result<Texture> parse_tim_texture(Bytes file, std::string name) {
    using Out = sh::Result<Texture>;
    namespace tim = sh::formats::tim;
    auto parsed = tim::parse_tim(file);
    if (!parsed) {
        return Out::fail(name + ": " + parsed.error());
    }
    const tim::TimFile& source = parsed.value();
    if (source.depth == tim::Depth::Bpp24) {
        return Out::fail(name + ": 24-bit pictures are not supported");
    }
    Texture texture;
    texture.name = std::move(name);
    texture.bits = static_cast<std::uint8_t>(tim::bits_per_pixel(source.depth));
    texture.width = static_cast<std::uint16_t>(tim::pixel_width(source.depth, source.image_words));
    texture.height = source.image_height;
    texture.vram_x = source.image_x;
    texture.vram_y = source.image_y;
    if (texture.bits == 16) {
        texture.direct.reserve(source.data.size() / 2);
        for (std::size_t i = 0; i + 1 < source.data.size(); i += 2) {
            texture.direct.push_back(static_cast<std::uint16_t>(source.data[i] | source.data[i + 1] << 8));
        }
        return Out::ok(std::move(texture));
    }
    texture.indices = unpack_indices(source.data, texture.width, texture.height, texture.bits);
    const std::size_t colours = std::size_t{1} << texture.bits;
    if (!source.has_clut || source.clut.words.empty()) {
        return Out::fail(texture.name + ": an indexed picture without a palette");
    }
    // The block holds whole palettes one after another; the last one may be short.
    for (std::size_t at = 0; at < source.clut.words.size(); at += colours) {
        const std::size_t end = std::min(at + colours, source.clut.words.size());
        texture.palettes.emplace_back(source.clut.words.begin() + static_cast<std::ptrdiff_t>(at),
                                      source.clut.words.begin() + static_cast<std::ptrdiff_t>(end));
    }
    return Out::ok(std::move(texture));
}

EmbeddedTextureHeader read_embedded_header(const DataView& view, std::int64_t at) {
    return {view.i16(at), view.i16(at + 2), view.i16(at + 4), view.i16(at + 6), view.i32(at + 8)};
}

sh::Result<Texture> read_embedded_texture(const DataView& view, const EmbeddedTextureHeader& header,
                                          std::int64_t texels_at, std::size_t palette_words, std::int64_t* end) {
    using Out = sh::Result<Texture>;
    if (header.width <= 0 || header.height <= 0 || header.width > 256 || header.height > 256 ||
        (header.bits != 4 && header.bits != 8) || header.width % (header.bits == 4 ? 4 : 2) != 0) {
        return Out::fail("a texture of " + std::to_string(header.width) + "x" + std::to_string(header.height) + ", " +
                         std::to_string(header.bits) + " bits");
    }
    const std::int64_t texel_bytes = std::int64_t{header.width} * header.height * header.bits / 8;
    const std::int64_t palette_at = texels_at + texel_bytes;
    const auto palette_bytes = static_cast<std::int64_t>(palette_words * 2);
    if (!view.has(texels_at, texel_bytes + palette_bytes)) {
        return Out::fail("a texture outside the file");
    }
    Texture texture;
    texture.width = static_cast<std::uint16_t>(header.width);
    texture.height = static_cast<std::uint16_t>(header.height);
    texture.bits = static_cast<std::uint8_t>(header.bits);
    texture.indices = unpack_indices(view.slice(texels_at, texel_bytes), texture.width, texture.height, texture.bits);
    std::vector<std::uint16_t> palette(palette_words);
    for (std::size_t i = 0; i < palette_words; ++i) {
        palette[i] = view.u16(palette_at + static_cast<std::int64_t>(i * 2));
    }
    texture.palettes.push_back(std::move(palette));
    if (end != nullptr) {
        *end = palette_at + palette_bytes;
    }
    return Out::ok(std::move(texture));
}

}  // namespace blasto::fmt
