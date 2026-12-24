#include "formats/blasto/blo.h"

namespace blasto::fmt {
namespace {

constexpr std::int64_t kHeaderBytes = 0xB8;
constexpr std::int64_t kEffectNames = 16;
constexpr std::int32_t kMaxPolygons = 20000;
constexpr std::int32_t kMaxTextures = 256;

Vec3i read_vector(const DataView& view, std::int64_t at) { return {view.i32(at), view.i32(at + 4), view.i32(at + 8)}; }

}  // namespace

sh::Result<StaticModel> parse_blo(Bytes file) {
    using Out = sh::Result<StaticModel>;
    const DataView view(file);
    if (!view.has(0, kHeaderBytes)) {
        return Out::fail("BLO: shorter than its header");
    }
    StaticModel model;
    model.box_size = read_vector(view, 0x00);
    model.box_min = read_vector(view, 0x0C);
    model.file_bytes = view.i32(0x18);
    model.position = read_vector(view, 0x80);
    model.uses_level_textures = (view.u8(0x90) & 0xFF) != 0;
    if (model.file_bytes < kHeaderBytes || !view.has(0, model.file_bytes)) {
        return Out::fail("BLO: the size in the header does not fit the file");
    }

    std::int64_t at = view.i32(0x74);
    for (std::int64_t t = 0; t < kPolygonTypes; ++t) {
        const std::int32_t count = view.i32(0x1C + t * 4);
        const auto type = static_cast<PolygonType>(t);
        if (count == 0) {
            continue;
        }
        if ((type != PolygonType::Gouraud && type != PolygonType::TexturedGouraud) || count < 0 ||
            count > kMaxPolygons) {
            return Out::fail("BLO: " + std::to_string(count) + " polygons of type " + std::to_string(t));
        }
        for (std::int32_t i = 0; i < count; ++i) {
            StaticPolygon polygon = read_static_polygon(view, at, type, true);
            polygon.index = static_cast<std::uint32_t>(model.polygons.size());
            model.polygons.push_back(polygon);
            at += static_polygon_bytes(type);
        }
    }

    const std::int64_t names_at = view.i32(0x70);
    for (std::int64_t i = 0; i < kEffectNames; ++i) {
        model.effect_names.push_back(view.text(names_at + i * 8, 8));
    }

    const std::int32_t texture_count = view.i32(0x6C);
    const std::int64_t textures_at = view.i32(0x78);
    if (texture_count < 0 || texture_count > kMaxTextures) {
        return Out::fail("BLO: " + std::to_string(texture_count) + " textures");
    }
    for (std::int32_t i = 0; i < texture_count; ++i) {
        const std::int64_t header_at = textures_at + i * kEmbeddedTextureHeaderBytes;
        const EmbeddedTextureHeader header = read_embedded_header(view, header_at);
        const std::size_t palette_words = header.bits == 4 ? 16 : 64;
        auto texture = read_embedded_texture(view, header, header_at + header.offset, palette_words, nullptr);
        if (!texture) {
            return Out::fail("BLO: texture " + std::to_string(i) + ": " + texture.error());
        }
        model.textures.push_back(std::move(texture.value()));
        model.texture_name_indices.push_back(header.name_index);
    }
    if (view.overrun()) {
        return Out::fail("BLO: truncated");
    }
    if (!model.uses_level_textures) {
        for (const StaticPolygon& polygon : model.polygons) {
            if (is_textured(polygon.type) && (polygon.texture < 0 || polygon.texture >= texture_count)) {
                return Out::fail("BLO: polygon " + std::to_string(polygon.index) + " has no texture");
            }
        }
    }
    return Out::ok(std::move(model));
}

}  // namespace blasto::fmt
