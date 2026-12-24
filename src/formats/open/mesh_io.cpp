#include "formats/open/mesh_io.h"

#include "formats/common/json.h"
#include "formats/open/named_lists.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>

namespace blasto::open {
namespace {

namespace gltf = sh::gltf;
using fmt::Vec3i;

float to_light(float shown) { return shown <= 0.04045f ? shown / 12.92f : std::pow((shown + 0.055f) / 1.055f, 2.4f); }
float to_shown(float light) {
    return light <= 0.0031308f ? light * 12.92f : 1.055f * std::pow(light, 1.0f / 2.4f) - 0.055f;
}

struct VertexKey {
    std::array<std::int32_t, 3> position;
    std::array<std::int16_t, 3> normal;
    std::array<std::int16_t, 2> uv;
    std::array<std::uint8_t, 4> colour;  // the last: with a picture
    std::int16_t texture;                // its size is in the coordinates

    bool operator==(const VertexKey&) const = default;
};
struct VertexKeyHash {
    std::size_t operator()(const VertexKey& key) const {
        std::array<std::uint64_t, 4> words{};
        static_assert(sizeof(VertexKey) <= sizeof words);
        std::memcpy(words.data(), &key, sizeof key);
        std::uint64_t h = 0;
        for (const std::uint64_t w : words) h = (h ^ w) * 0x9E3779B97F4A7C15ull, h ^= h >> 31;
        return static_cast<std::size_t>(h);
    }
};

PictureSize known_size(PictureSize size) { return size.width == 0 || size.height == 0 ? kUnknownSize : size; }

// The texel a coordinate means: the middle of texel 5 of 64 is 5.5 / 64. The far edge of a picture is its last texel.
int texel(float coordinate, int size) {
    constexpr double kFar = 1e6;
    return static_cast<int>(std::floor(std::clamp(static_cast<double>(coordinate) * size, -kFar, kFar) - 0.01));
}

// The normal of the file, when the triangle is flat and it is about right: it was computed before the corners were
// rounded. Zero otherwise. The game's points into the ground.
fmt::Vec3s flat_normal(std::span<const float> normals, const std::array<std::uint32_t, 3>& corner,
                       const std::array<float, 16>& m, const std::array<Vec3i, 3>& corners) {
    const std::size_t v = corner[0];
    for (std::size_t axis = 0; axis < 3; ++axis) {
        constexpr float kSame = 0.002f;
        const float value = normals[v * 3 + axis];
        if (std::abs(normals[corner[1] * 3 + axis] - value) > kSame ||
            std::abs(normals[corner[2] * 3 + axis] - value) > kSame) {
            return {};
        }
    }
    // Turned and moved, or scaled by the same everywhere: else the corners have to tell.
    std::array<double, 3> at{};
    for (std::size_t r = 0; r < 3; ++r) {
        at[r] = double(m[r]) * normals[v * 3] + double(m[4 + r]) * normals[v * 3 + 1] +
                double(m[8 + r]) * normals[v * 3 + 2];
    }
    const double length = std::sqrt(at[0] * at[0] + at[1] * at[1] + at[2] * at[2]);
    if (length < 1e-6) return {};
    const auto part = [length](double x) { return static_cast<std::int16_t>(std::lround(x / length * 32767.0)); };
    const fmt::Vec3s out{part(-at[0]), part(at[1]), part(at[2])};
    const fmt::Vec3s computed = normal_of(corners);
    constexpr double kAboutRight = 0.9 * 32767.0 * 32767.0;
    const double cosine = double(out.x) * computed.x + double(out.y) * computed.y + double(out.z) * computed.z;
    return cosine > kAboutRight ? out : fmt::Vec3s{};
}

}  // namespace

std::array<float, 3> to_metres(const Vec3i& v) {
    return {static_cast<float>(v.x) / kUnitsPerMetre, static_cast<float>(-v.y) / kUnitsPerMetre,
            static_cast<float>(-v.z) / kUnitsPerMetre};
}

Vec3i to_units(const std::array<double, 3>& metres) {
    const auto whole = [](double v) {
        constexpr double kFar = 1e9;
        return static_cast<std::int32_t>(std::lround(std::clamp(v * kUnitsPerMetre, -kFar, kFar)));
    };
    return {whole(metres[0]), whole(-metres[1]), whole(-metres[2])};
}

std::uint16_t shown_colour(std::uint8_t value, bool textured) {
    const float shown = std::min(1.0f, static_cast<float>(value) / (textured ? 128.0f : 255.0f));
    return static_cast<std::uint16_t>(std::lround(to_light(shown) * 65535.0f));
}

std::uint8_t game_colour(float light, bool textured) {
    const float shown = to_shown(std::clamp(light, 0.0f, 1.0f)) * (textured ? 128.0f : 255.0f);
    return static_cast<std::uint8_t>(std::lround(std::clamp(shown, 0.0f, 255.0f)));
}

bool to_texels(const std::array<std::array<float, 2>, 3>& coordinates, PictureSize picture,
               std::array<fmt::Uv8, 3>& out) {
    bool fits = true;
    for (std::size_t axis = 0; axis < 2; ++axis) {
        const int size = axis == 0 ? picture.width : picture.height;
        std::array<int, 3> at{};
        for (std::size_t c = 0; c < 3; ++c) at[c] = texel(coordinates[c][axis], size);
        const auto [low, high] = std::minmax({at[0], at[1], at[2]});
        int shift = 0;
        // A picture repeats, so the polygon may move by whole pictures.
        if (low < -1 || high > 255) shift = -static_cast<int>(std::floor(double(low + 1) / size)) * size;
        fits = fits && high + shift <= 255;
        for (std::size_t c = 0; c < 3; ++c) {
            (axis == 0 ? out[c].u : out[c].v) = static_cast<std::uint8_t>(std::clamp(at[c] + shift, 0, 255));
        }
    }
    return fits;
}

int MeshWriter::material_of(const PolygonKind& kind, std::span<const std::string> effects) {
    std::string name = kind_name(kind, pictures_.names, effects);
    const auto [it, fresh] = materials_.try_emplace(name + '\n' + std::to_string(kind.texture),
                                                    static_cast<int>(document_.materials.size()));
    if (!fresh) return it->second;
    gltf::Material material;
    material.double_sided = kind.type == fmt::PolygonType::Water;
    if (!kind.visible) {
        // Seen through, so that the level behind the walls can be worked on.
        material.base_color = {1.0f, 0.1f, 0.5f, 0.25f};
        material.alpha_mode = gltf::AlphaMode::Blend;
    } else if (kind.texture >= 0 && static_cast<std::size_t>(kind.texture) < pictures_.pictures.size() &&
               !pictures_.pictures[static_cast<std::size_t>(kind.texture)].uri.empty()) {
        const auto [texture, added] = textures_.try_emplace(kind.texture, static_cast<int>(document_.textures.size()));
        if (added) {
            document_.textures.push_back({pictures_.pictures[static_cast<std::size_t>(kind.texture)].uri, true});
        }
        material.texture = texture->second;
        material.alpha_mode = gltf::AlphaMode::Mask;  // texels of alpha 128 are solid on these
        material.alpha_cutoff = 0.25f;
    }
    if (kind.translucent) material.alpha_mode = gltf::AlphaMode::Blend;
    // Some programs cut long names (Blender 4 at 63 bytes); the whole one stands here as well.
    material.extras = "{\"blasto\":" + sh::json::quote(name) + "}";
    material.name = std::move(name);
    document_.materials.push_back(std::move(material));
    return it->second;
}

int MeshWriter::add(std::string name, std::span<const LoosePolygon> polygons, std::span<const std::string> effects,
                    std::vector<std::uint32_t>& order) {
    if (polygons.empty()) return -1;
    std::map<PolygonKind, std::vector<std::uint32_t>> groups;
    bool any_visible = false, any_textured = false;
    for (std::size_t i = 0; i < polygons.size(); ++i) {
        const fmt::StaticPolygon& p = polygons[i].polygon;
        any_visible = any_visible || p.visible;
        any_textured = any_textured || (p.visible && fmt::is_textured(p.type));
        groups[kind_of(p)].push_back(static_cast<std::uint32_t>(i));
    }
    gltf::Mesh mesh;
    mesh.name = std::move(name);
    mesh.shared_vertices = true;
    gltf::Primitive shared;  // the vertices of all
    std::unordered_map<VertexKey, std::uint32_t, VertexKeyHash> known;
    std::array<std::array<std::uint16_t, 256>, 2> shown;
    for (std::size_t v = 0; v < 256; ++v) {
        shown[0][v] = shown_colour(static_cast<std::uint8_t>(v), false);
        shown[1][v] = shown_colour(static_cast<std::uint8_t>(v), true);
    }
    for (const auto& [kind, members] : groups) {
        gltf::Primitive part;
        part.material = material_of(kind, effects);
        const bool textured = kind.visible && fmt::is_textured(kind.type);
        PictureSize size = kUnknownSize;
        if (kind.texture >= 0 && static_cast<std::size_t>(kind.texture) < pictures_.pictures.size()) {
            size = known_size(pictures_.pictures[static_cast<std::size_t>(kind.texture)].size);
        }
        for (const std::uint32_t number : members) {
            const LoosePolygon& loose = polygons[number];
            const fmt::Vec3s& n = loose.polygon.normal;
            order.push_back(number);
            // The game's corners run clockwise when seen from the front.
            for (const std::size_t c : {0u, 2u, 1u}) {
                const Vec3i& at = loose.corners[c];
                const fmt::Rgb8& colour = loose.polygon.colours[c];
                const fmt::Uv8& uv = loose.polygon.uv[c];
                VertexKey key{{at.x, at.y, at.z},
                              {n.x, n.y, n.z},
                              {uv.u, uv.v},
                              {colour.r, colour.g, colour.b, static_cast<std::uint8_t>(textured)},
                              textured ? kind.texture : std::int16_t{-1}};
                const auto [it, fresh] = known.try_emplace(key, static_cast<std::uint32_t>(known.size()));
                part.indices.push_back(it->second);
                if (!fresh) continue;
                const std::array<float, 3> p = to_metres(at);
                shared.positions.insert(shared.positions.end(), p.begin(), p.end());
                // Those of the game point into the ground.
                const float length = std::sqrt(float(n.x) * n.x + float(n.y) * n.y + float(n.z) * n.z);
                if (length > 0) {
                    shared.normals.insert(shared.normals.end(), {-n.x / length, n.y / length, n.z / length});
                } else {
                    shared.normals.insert(shared.normals.end(), {0.0f, 1.0f, 0.0f});
                }
                if (any_textured) {
                    shared.texcoords.push_back((static_cast<float>(uv.u) + 0.5f) / static_cast<float>(size.width));
                    shared.texcoords.push_back((static_cast<float>(uv.v) + 0.5f) / static_cast<float>(size.height));
                }
                if (any_visible) {
                    const auto& table = shown[textured ? 1 : 0];
                    shared.colors16.insert(shared.colors16.end(),
                                           {table[colour.r], table[colour.g], table[colour.b], 65535});
                    shared.colors1.insert(shared.colors1.end(), {colour.r, colour.g, colour.b, 255});
                }
            }
        }
        mesh.primitives.push_back(std::move(part));
    }
    std::vector<std::uint32_t> indices = std::move(mesh.primitives.front().indices);
    const int material = mesh.primitives.front().material;
    mesh.primitives.front() = std::move(shared);
    mesh.primitives.front().indices = std::move(indices);
    mesh.primitives.front().material = material;
    document_.meshes.push_back(std::move(mesh));
    return static_cast<int>(document_.meshes.size()) - 1;
}

void note_lost_colours(const gltf::ReadFile& file, std::string_view info_key, Report* report) {
    const auto is_ours = [&](const gltf::ReadNode& node) { return !extras_text(node.extras, info_key).empty(); };
    if (report == nullptr || std::ranges::none_of(file.nodes, is_ours)) return;
    for (const gltf::ReadMesh& mesh : file.meshes) {
        for (const gltf::ReadPrimitive& part : mesh.primitives) {
            if (part.colors1 >= 0) return;
        }
    }
    report->note(
        "the second set of vertex colours is gone, and with it all light above that of the pictures: export "
        "all vertex colours");
}

sh::Result<void> read_mesh(gltf::ReadFile& file, const gltf::ReadMesh& mesh, const std::array<float, 16>* world,
                           std::span<const MaterialUse> materials, std::vector<LoosePolygon>& out, Report* report) {
    using Out = sh::Result<void>;
    static const MaterialUse kNoMaterial;
    std::size_t cramped = 0;
    bool mirrored = false;
    if (world != nullptr) {
        const auto& m = *world;
        mirrored = m[0] * (m[5] * m[10] - m[6] * m[9]) - m[4] * (m[1] * m[10] - m[2] * m[9]) +
                       m[8] * (m[1] * m[6] - m[2] * m[5]) <
                   0;
    }
    std::size_t triangles = 0;
    for (const gltf::ReadPrimitive& part : mesh.primitives) triangles += part.indices.size() / 3;
    out.reserve(out.size() + triangles);
    for (const gltf::ReadPrimitive& part : mesh.primitives) {
        const std::span<const float> positions = file.floats(part.positions);
        const std::span<const float> uvs = file.floats(part.texcoords);
        // The exact file has its own numbers for these.
        const std::span<const float> normals = world != nullptr ? file.floats(part.normals) : std::span<const float>{};
        const std::span<const std::uint8_t> exact = file.bytes(part.colors1);
        std::span<const float> colours =
            world == nullptr && !exact.empty() ? std::span<const float>{} : file.floats(part.colors);
        const std::span<const float> second = exact.empty() ? file.floats(part.colors1) : std::span<const float>{};
        const std::size_t n = part.vertices;
        if (positions.size() != n * 3) return Out::fail("mesh \"" + mesh.name + "\": its positions are damaged");
        const std::size_t colour_width = n != 0 ? colours.size() / n : 0;
        if (colour_width < 3) colours = {};
        const MaterialUse& use = part.material >= 0 && static_cast<std::size_t>(part.material) < materials.size()
                                     ? materials[static_cast<std::size_t>(part.material)]
                                     : kNoMaterial;
        LoosePolygon loose;
        apply_kind(use.kind, loose.polygon);
        const bool textured = use.kind.visible && fmt::is_textured(use.kind.type);
        const bool has_uv = textured && uvs.size() == n * 2;
        if (textured && !has_uv && report != nullptr) {
            report->note("mesh \"" + mesh.name + "\" has a picture but no texture coordinates");
        }
        for (std::size_t i = 0; i + 2 < part.indices.size(); i += 3) {
            const std::array<std::uint32_t, 3> corner = {part.indices[i], part.indices[i + (mirrored ? 1 : 2)],
                                                         part.indices[i + (mirrored ? 2 : 1)]};
            std::array<std::array<float, 2>, 3> uv{};
            for (std::size_t c = 0; c < 3; ++c) {
                const std::size_t v = corner[c];
                const float* p = &positions[v * 3];
                if (world == nullptr) {
                    loose.corners[c] = {static_cast<std::int32_t>(p[0] * kUnitsPerMetre),
                                        static_cast<std::int32_t>(-p[1] * kUnitsPerMetre),
                                        static_cast<std::int32_t>(-p[2] * kUnitsPerMetre)};
                } else {
                    const auto& m = *world;
                    std::array<double, 3> at{};
                    for (std::size_t r = 0; r < 3; ++r) {
                        at[r] = double(m[r]) * p[0] + double(m[4 + r]) * p[1] + double(m[8 + r]) * p[2] + m[12 + r];
                    }
                    loose.corners[c] = to_units(at);
                }
                if (has_uv) uv[c] = {uvs[v * 2], uvs[v * 2 + 1]};
                if (!use.kind.visible) continue;
                fmt::Rgb8& colour = loose.polygon.colours[c];
                if (world == nullptr && !exact.empty()) {
                    colour = {exact[v * 4], exact[v * 4 + 1], exact[v * 4 + 2]};
                    continue;
                }
                const std::array<std::uint8_t*, 3> channels = {&colour.r, &colour.g, &colour.b};
                for (std::size_t k = 0; k < 3; ++k) {
                    const float shown = (colours.empty() ? 1.0f : colours[v * colour_width + k]) * use.factor[k];
                    *channels[k] = game_colour(shown, textured);
                    // Brighter than the picture: only the second set knows, as long as nobody painted here.
                    const float number = !exact.empty()           ? static_cast<float>(exact[v * 4 + k]) / 255.0f
                                         : second.size() == n * 4 ? second[v * 4 + k]
                                                                  : -1.0f;
                    if (number < 0) continue;
                    const int value = static_cast<int>(std::lround(std::clamp(number, 0.0f, 1.0f) * 255.0f));
                    if (std::abs(std::min(value, textured ? 128 : 255) - *channels[k]) <= 2) {
                        *channels[k] = static_cast<std::uint8_t>(value);
                    }
                }
            }
            if (normals.size() == n * 3) {
                loose.polygon.normal = flat_normal(normals, corner, *world, loose.corners);
            }
            if (has_uv && !to_texels(uv, use.size, loose.polygon.uv)) ++cramped;
            out.push_back(loose);
        }
    }
    if (cramped != 0 && report != nullptr) {
        report->note("mesh \"" + mesh.name + "\": on " + std::to_string(cramped) +
                     " triangles the picture repeats too often (256 texels at most); divide them");
    }
    return Out::ok();
}

}  // namespace blasto::open
