#include "editor/document/import_mesh.h"

#include "formats/gltf/gltf_reader.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <sstream>

namespace blasto::editor {
namespace {

using Mesh = std::vector<MeshTriangle>;
using R = sh::Result<Mesh>;
constexpr double kUnitsPerMetre = 256.0;
constexpr std::size_t kMostTriangles = 60000;

// Up is +y there and -y here; half a turn about x, so that nothing is mirrored.
Vec3d to_level(double x, double y, double z, double scale) { return Vec3d{x, -y, -z} * (kUnitsPerMetre * scale); }

std::uint8_t byte(double v) { return static_cast<std::uint8_t>(std::clamp(std::lround(v), 0l, 255l)); }

std::string stem(const std::string& path) {
    const std::size_t slash = path.find_last_of("/\\");
    const std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
    return name.substr(0, name.find_last_of('.'));
}

}  // namespace

R read_glb(std::span<const std::uint8_t> bytes, double scale) {
    auto opened = sh::gltf::ReadFile::open(bytes);
    if (!opened) return R::fail(opened.error());
    sh::gltf::ReadFile& file = *opened.value();
    Mesh out;
    for (const auto& node : file.nodes) {
        if (node.mesh < 0) continue;
        const auto& m = node.world;
        const double det = m[0] * (m[5] * m[10] - m[6] * m[9]) - m[4] * (m[1] * m[10] - m[2] * m[9]) +
                           m[8] * (m[1] * m[6] - m[2] * m[5]);
        for (const auto& p : file.meshes[static_cast<std::size_t>(node.mesh)].primitives) {
            const auto at = file.floats(p.positions);
            const auto uv = p.texcoords >= 0 ? file.floats(p.texcoords) : std::span<const float>{};
            const auto colours = p.colors >= 0 ? file.floats(p.colors) : std::span<const float>{};
            const std::size_t parts = p.vertices != 0 ? colours.size() / p.vertices : 0;
            std::string material;
            std::array<float, 4> factor{1, 1, 1, 1};
            if (p.material >= 0) {
                const auto& used = file.materials[static_cast<std::size_t>(p.material)];
                factor = used.base_color;
                material = used.name;
                if (used.image >= 0) {
                    const auto& image = file.images[static_cast<std::size_t>(used.image)];
                    material = stem(!image.uri.empty() ? image.uri : image.name);
                }
            }
            for (std::size_t i = 0; i + 2 < p.indices.size(); i += 3) {
                MeshTriangle t;
                t.material = material;
                for (std::size_t k = 0; k < 3; ++k) {
                    // Corners go round against the clock there, with it here; a matrix that mirrors turns them already.
                    const std::size_t v = p.indices[i + (det < 0.0 ? k : 2 - k)];
                    if ((v + 1) * 3 > at.size()) return R::fail("a triangle without its corners");
                    const double x = at[v * 3], y = at[v * 3 + 1], z = at[v * 3 + 2];
                    t.at[k] = to_level(m[0] * x + m[4] * y + m[8] * z + m[12], m[1] * x + m[5] * y + m[9] * z + m[13],
                                       m[2] * x + m[6] * y + m[10] * z + m[14], scale);
                    if ((v + 1) * 2 <= uv.size()) t.uv[k] = {uv[v * 2], uv[v * 2 + 1]};
                    const auto part = [&](std::size_t c) {
                        const double own = parts >= 3 ? colours[v * parts + c] : 1.0;
                        // Light to what is seen; 128 = the picture as it is.
                        return byte(std::pow(std::clamp(own * factor[c], 0.0, 1.0), 1.0 / 2.2) * 128.0);
                    };
                    t.colours[k] = {part(0), part(1), part(2)};
                }
                out.push_back(std::move(t));
                if (out.size() > kMostTriangles)
                    return R::fail("more than " + std::to_string(kMostTriangles) + " triangles");
            }
        }
    }
    if (out.empty()) return R::fail("no triangles in it");
    return R::ok(std::move(out));
}

R read_obj(std::string_view text, double scale) {
    std::vector<Vec3d> places;
    std::vector<std::array<double, 2>> uvs;
    std::string material;
    Mesh out;
    std::istringstream lines{std::string(text)};
    int number = 0;
    for (std::string line; std::getline(lines, line);) {
        ++number;
        std::istringstream words(line);
        std::string kind;
        words >> kind;
        const auto wrong = [&](const char* what) { return R::fail("line " + std::to_string(number) + ": " + what); };
        if (kind == "v") {
            double x = 0, y = 0, z = 0;
            if (!(words >> x >> y >> z)) return wrong("a corner needs three numbers");
            places.push_back(to_level(x, y, z, scale));
        } else if (kind == "vt") {
            double u = 0, v = 0;
            words >> u >> v;
            uvs.push_back({u, 1.0 - v});
        } else if (kind == "usemtl") {
            words >> material;
        } else if (kind == "f") {
            struct Corner {
                std::size_t place;
                std::array<double, 2> uv;
            };
            std::vector<Corner> corners;
            for (std::string word; words >> word;) {
                const auto index = [](const std::string& s, std::size_t count) -> std::optional<std::size_t> {
                    if (s.empty()) return std::nullopt;
                    const long i = std::strtol(s.c_str(), nullptr, 10);
                    const long at = i < 0 ? static_cast<long>(count) + i : i - 1;
                    return at >= 0 && at < static_cast<long>(count) ? std::optional(static_cast<std::size_t>(at))
                                                                    : std::nullopt;
                };
                const std::size_t slash = word.find('/');
                const auto place = index(word.substr(0, slash), places.size());
                if (!place) return wrong("a face names a corner that is not there");
                std::array<double, 2> uv{};
                if (slash != std::string::npos) {
                    const std::string rest = word.substr(slash + 1);
                    if (const auto t = index(rest.substr(0, rest.find('/')), uvs.size())) uv = uvs[*t];
                }
                corners.push_back({*place, uv});
            }
            for (std::size_t i = 2; i < corners.size(); ++i) {
                MeshTriangle t;
                t.material = material;
                const std::array<const Corner*, 3> c{&corners[i], &corners[i - 1], &corners[0]};  // with the clock
                for (std::size_t k = 0; k < 3; ++k) t.at[k] = places[c[k]->place], t.uv[k] = c[k]->uv;
                out.push_back(std::move(t));
                if (out.size() > kMostTriangles)
                    return R::fail("more than " + std::to_string(kMostTriangles) + " triangles");
            }
        }
    }
    if (out.empty()) return R::fail("no faces in it");
    return R::ok(std::move(out));
}

R read_mesh(const std::filesystem::path& file, double scale) {
    std::ifstream in(file, std::ios::binary);
    if (!in) return R::fail("cannot read " + file.string());
    const std::string text{std::istreambuf_iterator<char>(in), {}};
    std::string kind = file.extension().string();
    for (char& c : kind) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (kind == ".glb") return read_glb({reinterpret_cast<const std::uint8_t*>(text.data()), text.size()}, scale);
    if (kind == ".obj") return read_obj(text, scale);
    return R::fail("only .glb and .obj can be read, not " + kind);
}

Polygons put_mesh(Document& document, const Mesh& mesh, const Vec3i& at,
                  const std::function<Id(const std::string& name)>& texture) {
    Vec3d low{1e30, 1e30, 1e30}, high{-1e30, -1e30, -1e30};
    for (const MeshTriangle& t : mesh)
        for (const Vec3d& v : t.at) {
            low = {std::min(low.x, v.x), std::min(low.y, v.y), std::min(low.z, v.z)};
            high = {std::max(high.x, v.x), std::max(high.y, v.y), std::max(high.z, v.z)};
        }
    const Vec3d foot{(low.x + high.x) / 2, high.y, (low.z + high.z) / 2};
    std::map<std::string, Id> pictures;
    Polygons made;
    for (const MeshTriangle& t : mesh) {
        Polygon p;
        for (std::size_t i = 0; i < 3; ++i) p.at[i] = rounded(to_double(at) + t.at[i] - foot);
        if (p.at[0] == p.at[1] || p.at[1] == p.at[2] || p.at[2] == p.at[0]) continue;
        p.colours = t.colours;
        if (!t.material.empty()) {
            const auto [it, fresh] = pictures.try_emplace(t.material, kNone);
            if (fresh) it->second = texture(t.material);
            p.texture = it->second;
        }
        if (p.texture != kNone) {
            p.type = fmt::PolygonType::TexturedGouraud;
            const TextureEntry& picture = document.textures()[p.texture];
            for (std::size_t i = 0; i < 3; ++i)
                p.uv[i] = {static_cast<std::int32_t>(std::lround(t.uv[i][0] * picture.width())),
                           static_cast<std::int32_t>(std::lround(t.uv[i][1] * picture.height()))};
        }
        if (p.texture == kNone)  // without a picture 255 is full
            for (Rgb8& c : p.colours)
                for (std::uint8_t* v : {&c.r, &c.g, &c.b}) *v = static_cast<std::uint8_t>(std::min(*v * 2, 255));
        made.push_back(document.add(p));
    }
    return made;
}

}  // namespace blasto::editor
