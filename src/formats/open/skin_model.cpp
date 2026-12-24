#include "formats/open/skin_model.h"

#include "formats/common/json.h"
#include "formats/open/exact_part.h"
#include "formats/open/json_fields.h"
#include "formats/open/named_lists.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <map>
#include <numbers>
#include <tuple>

namespace blasto::open {
namespace {

namespace gltf = sh::gltf;
using fmt::BoneKey;
using fmt::SkinModel;
using fmt::SkinPolygon;
using fmt::SkinPolygonType;
using fmt::Vec3i;
using fmt::Vec3s;

constexpr std::string_view kInfoKey = "blasto_skin";
constexpr std::string_view kNoTexture = "colour", kMirror = "mirror";
constexpr std::uint32_t kExactVersion = 1;
constexpr float kFramesPerSecond = 30.0f;
constexpr std::size_t kMostBones = 256, kMostPolygons = 20'000, kMostVertices = 65'535, kMostFrames = 8192;

// ---- Small matrices, in double --------------------------------------------------------------------------------------

using Matrix3 = std::array<std::array<double, 3>, 3>;
using Vector3 = std::array<double, 3>;

struct Rigid {
    Matrix3 turn{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
    Vector3 at{};
};

Vector3 apply(const Matrix3& m, const Vector3& v) {
    Vector3 out{};
    for (std::size_t r = 0; r < 3; ++r) out[r] = m[r][0] * v[0] + m[r][1] * v[1] + m[r][2] * v[2];
    return out;
}
Matrix3 transposed(const Matrix3& m) {
    Matrix3 out{};
    for (std::size_t r = 0; r < 3; ++r) {
        for (std::size_t c = 0; c < 3; ++c) out[r][c] = m[c][r];
    }
    return out;
}
Matrix3 product(const Matrix3& a, const Matrix3& b) {
    Matrix3 out{};
    for (std::size_t r = 0; r < 3; ++r) {
        for (std::size_t c = 0; c < 3; ++c) out[r][c] = a[r][0] * b[0][c] + a[r][1] * b[1][c] + a[r][2] * b[2][c];
    }
    return out;
}
// `b` seen from `a`.
Rigid relative(const Rigid& a, const Rigid& b) {
    const Matrix3 back = transposed(a.turn);
    return {product(back, b.turn), apply(back, {b.at[0] - a.at[0], b.at[1] - a.at[1], b.at[2] - a.at[2]})};
}

using Matrix4 = std::array<double, 16>;  // column-major

Matrix4 product(const Matrix4& a, const Matrix4& b) {
    Matrix4 out{};
    for (std::size_t c = 0; c < 4; ++c) {
        for (std::size_t r = 0; r < 4; ++r) {
            for (std::size_t k = 0; k < 4; ++k) out[c * 4 + r] += a[k * 4 + r] * b[c * 4 + k];
        }
    }
    return out;
}
Matrix4 widened(const std::array<float, 16>& m) {
    Matrix4 out{};
    std::copy(m.begin(), m.end(), out.begin());
    return out;
}
Matrix4 matrix_of(const std::array<float, 3>& t, const std::array<double, 4>& q, const std::array<float, 3>& s) {
    const auto [x, y, z, w] = q;
    return {(1 - 2 * (y * y + z * z)) * s[0],
            2 * (x * y + z * w) * s[0],
            2 * (x * z - y * w) * s[0],
            0,
            2 * (x * y - z * w) * s[1],
            (1 - 2 * (x * x + z * z)) * s[1],
            2 * (y * z + x * w) * s[1],
            0,
            2 * (x * z + y * w) * s[2],
            2 * (y * z - x * w) * s[2],
            (1 - 2 * (x * x + y * y)) * s[2],
            0,
            t[0],
            t[1],
            t[2],
            1};
}

// The rotation and place of a node in the axes and units of the game. `scale` receives the size of its axes.
Rigid rigid_of(const Matrix4& m, double* scale = nullptr) {
    constexpr std::array<double, 3> kFlip = {1, -1, -1};
    Rigid out;
    double size = 0;
    std::array<Vector3, 3> axes{};
    for (std::size_t c = 0; c < 3; ++c) {
        // Gram-Schmidt: an uneven scale leaves no rotation as it was.
        Vector3 axis = {m[c * 4], m[c * 4 + 1], m[c * 4 + 2]};
        size += std::sqrt(axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2]) / 3;
        for (std::size_t before = 0; before < c; ++before) {
            const Vector3& b = axes[before];
            const double along = axis[0] * b[0] + axis[1] * b[1] + axis[2] * b[2];
            for (std::size_t k = 0; k < 3; ++k) axis[k] -= along * b[k];
        }
        const double length = std::sqrt(axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2]);
        for (std::size_t k = 0; k < 3; ++k) axis[k] = length > 1e-9 ? axis[k] / length : (k == c ? 1.0 : 0.0);
        axes[c] = axis;
    }
    for (std::size_t r = 0; r < 3; ++r) {
        for (std::size_t c = 0; c < 3; ++c) out.turn[r][c] = axes[c][r] * kFlip[r] * kFlip[c];
        out.at[r] = m[12 + r] * kFlip[r] * kUnitsPerMetre;
    }
    if (scale != nullptr) *scale = size;
    return out;
}

// ---- Angles ---------------------------------------------------------------------------------------------------------

using Quaternion = std::array<double, 4>;  // xyzw

Quaternion product(const Quaternion& a, const Quaternion& b) {
    return {
        a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1], a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0],
        a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3], a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2]};
}

// Rz * Ry * Rx in glTF's axes, where the turns about y and z go the other way.
Quaternion rotation_of(const BoneKey& key) {
    const auto half = [](std::int32_t angle) { return angle * std::numbers::pi / 4096.0; };
    const Quaternion x = {std::sin(half(key.rx)), 0, 0, std::cos(half(key.rx))};
    const Quaternion y = {0, -std::sin(half(key.ry)), 0, std::cos(half(key.ry))};
    const Quaternion z = {0, 0, -std::sin(half(key.rz)), std::cos(half(key.rz))};
    return product(product(z, y), x);
}

// The angles of a rotation, of the two ways to write it the one nearer to the frame before.
std::array<std::int32_t, 3> angles_of(const Matrix3& m, const std::array<std::int32_t, 3>* before) {
    constexpr double kUnits = 4096.0 / (2.0 * std::numbers::pi);
    // The packed steps, which rx and the other two count from different ends.
    const auto packed = [](double angle, std::int32_t step, bool turned) {
        std::int32_t v = static_cast<std::int32_t>(std::lround(angle * kUnits / step)) * step % 4096;
        const std::int32_t low = turned ? -2048 + step : -2048, high = turned ? 2048 : 2048 - step;
        if (v < low) v += 4096;
        if (v > high) v -= 4096;
        return v;
    };
    const auto candidate = [&](double x, double y, double z) {
        return std::array<std::int32_t, 3>{packed(x, 2, false), packed(y, 2, true), packed(z, 4, true)};
    };
    const double sine = std::clamp(-m[2][0], -1.0, 1.0);
    constexpr double kUpright = 0.999998;
    if (std::abs(sine) > kUpright) {
        // Two of the axes are one: rx stays as it was.
        const double x = before != nullptr ? (*before)[0] / kUnits : 0.0;
        const double sum = sine > 0 ? x - std::atan2(m[0][1], m[1][1]) : std::atan2(-m[0][1], m[1][1]) - x;
        return candidate(x, std::asin(sine), sum);
    }
    const double x = std::atan2(m[2][1], m[2][2]), y = std::asin(sine), z = std::atan2(m[1][0], m[0][0]);
    const auto one = candidate(x, y, z);
    if (before == nullptr) return one;
    const auto other = candidate(x + std::numbers::pi, std::numbers::pi - y, z + std::numbers::pi);
    const auto distance = [&](const std::array<std::int32_t, 3>& a) {
        return std::abs(a[0] - (*before)[0]) + std::abs(a[1] - (*before)[1]) + std::abs(a[2] - (*before)[2]);
    };
    return distance(one) <= distance(other) ? one : other;
}

// ---- What is in the file besides the meshes -------------------------------------------------------------------------

std::string node_name(const fmt::Bone& bone) {
    std::string name = "bone" + picture_number(bone.number);
    if (!bone.name.empty()) name += " " + escaped_name(bone.name);
    return name;
}

// "bone07 HEAD": 7 and "HEAD"
std::pair<int, std::string> number_and_name(std::string_view name) {
    const std::vector<std::string> words = name_words(name);
    if (words.empty()) return {-1, {}};
    int number = -1;
    std::size_t next = 0;
    if (words[0].starts_with("bone")) {
        const char* end = words[0].data() + words[0].size();
        const auto result = std::from_chars(words[0].data() + 4, end, number);
        if (result.ec == std::errc{} && result.ptr == end) next = 1;
    }
    constexpr std::size_t kLongest = 4;
    std::string own = next < words.size() ? unescaped_name(words[next]) : std::string();
    if (own.size() > kLongest) own.clear();
    return {number, std::move(own)};
}

struct SkinKind {
    SkinPolygonType type = SkinPolygonType::Gouraud;
    int texture = -1;
    int uv_group = 0;
    bool translucent = false;

    auto operator<=>(const SkinKind&) const = default;
};

std::string kind_name(const SkinKind& kind, const std::vector<std::string>& pictures) {
    std::string name(kind.type == SkinPolygonType::Gouraud       ? std::string(kNoTexture)
                     : kind.type == SkinPolygonType::Environment ? std::string(kMirror)
                                                                 : pictures[static_cast<std::size_t>(kind.texture)]);
    if (kind.uv_group != 0) name += " face:" + std::to_string(kind.uv_group);
    if (kind.translucent) name += " add";
    return name;
}

void write_text(ByteWriter& out, const std::string& text) {
    out.u16(static_cast<std::uint16_t>(text.size()));
    out.bytes({reinterpret_cast<const std::uint8_t*>(text.data()), text.size()});
}

std::vector<std::uint8_t> exact_of(const SkinModel& model) {
    ByteWriter out;
    out.u32(kExactVersion);
    out.i32(model.frame_bytes), out.i32(model.frame_count), out.i32(model.dropped_polygons);
    out.u32(static_cast<std::uint32_t>(model.bones.size()));
    out.u32(static_cast<std::uint32_t>(model.vertices.size()));
    out.u32(static_cast<std::uint32_t>(model.polygons.size()));
    out.u32(static_cast<std::uint32_t>(model.textures.size()));
    const auto vector = [&](const Vec3s& v) { out.i16(v.x), out.i16(v.y), out.i16(v.z); };
    for (const fmt::Bone& bone : model.bones) {
        write_text(out, bone.name);
        out.i16(bone.parent), out.u8(bone.fixed_translation), vector(bone.translation);
        out.u16(bone.frame_offset), out.u16(bone.number);
    }
    for (const fmt::SkinVertex& vertex : model.vertices) vector(vertex.position), out.u16(vertex.bone);
    for (const SkinPolygon& p : model.polygons) {
        out.u8(static_cast<std::uint8_t>(p.type)), out.u8(p.translucent);
        for (const std::uint16_t v : p.vertices) out.u16(v);
        for (const Vec3s& n : p.normals) vector(n);
        out.u8(p.colour.r), out.u8(p.colour.g), out.u8(p.colour.b);
        for (const fmt::Uv8& uv : p.uv) out.u8(uv.u), out.u8(uv.v);
        out.i16(p.texture), out.u16(p.uv_group);
    }
    for (const fmt::Texture& texture : model.textures) {
        write_text(out, texture.name);
        out.u16(texture.width), out.u16(texture.height), out.u8(texture.bits);
    }
    out.bytes(model.frames);
    return out.take();
}

sh::Result<SkinModel> read_exact(fmt::Bytes exact) {
    using Out = sh::Result<SkinModel>;
    const auto damaged = [] { return Out::fail("its exact numbers are damaged"); };
    const fmt::DataView view(exact);
    std::int64_t at = 0;
    const auto u8 = [&] { return view.u8(at++); };
    const auto u16 = [&] { return view.u16((at += 2) - 2); };
    const auto i16 = [&] { return view.i16((at += 2) - 2); };
    const auto i32 = [&] { return view.i32((at += 4) - 4); };
    const auto vector = [&] {
        const std::int16_t x = i16(), y = i16(), z = i16();
        return Vec3s{x, y, z};
    };
    const auto text = [&] {
        const fmt::Bytes bytes = view.slice(at + 2, view.u16(at));
        at += 2 + static_cast<std::int64_t>(bytes.size());
        return std::string(bytes.begin(), bytes.end());
    };
    if (static_cast<std::uint32_t>(i32()) != kExactVersion) return damaged();
    SkinModel model;
    model.frame_bytes = i32(), model.frame_count = i32(), model.dropped_polygons = i32();
    const std::int32_t bones = i32(), vertices = i32(), polygons = i32(), textures = i32();
    if (bones < 1 || bones > static_cast<std::int32_t>(kMostBones) || vertices < 0 ||
        !view.has(at, std::int64_t{vertices} * 8) || polygons < 0 || !view.has(at, std::int64_t{polygons} * 37) ||
        textures < 0 || textures > 4096 || model.frame_count < 0 || model.frame_bytes < 0) {
        return damaged();
    }
    for (std::int32_t i = 0; i < bones; ++i) {
        fmt::Bone& bone = model.bones.emplace_back();
        bone.name = text();
        bone.parent = i16(), bone.fixed_translation = u8() != 0, bone.translation = vector();
        bone.frame_offset = u16(), bone.number = u16();
    }
    model.vertices.reserve(static_cast<std::size_t>(vertices));
    for (std::int32_t i = 0; i < vertices; ++i) {
        fmt::SkinVertex& vertex = model.vertices.emplace_back();
        vertex.position = vector(), vertex.bone = u16();
    }
    model.polygons.reserve(static_cast<std::size_t>(polygons));
    for (std::int32_t i = 0; i < polygons; ++i) {
        SkinPolygon& p = model.polygons.emplace_back();
        p.type = static_cast<SkinPolygonType>(u8()), p.translucent = u8() != 0;
        for (std::uint16_t& v : p.vertices) v = u16();
        for (Vec3s& n : p.normals) n = vector();
        p.colour.r = u8(), p.colour.g = u8(), p.colour.b = u8();
        for (fmt::Uv8& uv : p.uv) uv.u = u8(), uv.v = u8();
        p.texture = i16(), p.uv_group = u16();
    }
    for (std::int32_t i = 0; i < textures; ++i) {
        fmt::Texture& texture = model.textures.emplace_back();
        texture.name = text();
        texture.width = u16(), texture.height = u16(), texture.bits = u8();
    }
    const fmt::Bytes frames = view.slice(at, std::int64_t{model.frame_bytes} * model.frame_count);
    model.frames.assign(frames.begin(), frames.end());
    return view.overrun() ? damaged() : Out::ok(std::move(model));
}

std::string info_text(const SkinModel& model) {
    sh::json::Writer json;
    json.begin_object();
    json.key("textures").begin_array();
    for (const fmt::Texture& texture : model.textures) {
        json.begin_object().member("name", texture.name);
        write_list(json, "size", {texture.width, texture.height, texture.bits});
        json.end_object();
    }
    json.end_array().end_object();
    return json.take();
}

std::vector<fmt::Texture> known_pictures(const gltf::ReadFile& file) {
    std::vector<fmt::Texture> out;
    for (const gltf::ReadNode& node : file.nodes) {
        const auto parsed = sh::json::parse(extras_text(node.extras, kInfoKey));
        if (!parsed || !parsed.value().is_object()) continue;
        JsonErrors errors;
        const JsonFields fields(parsed.value(), errors, {"textures"});
        const auto* list = fields.find("textures");
        if (list == nullptr) continue;
        for (const auto& value : list->array()) {
            const JsonFields texture(value, errors, {"name", "size"});
            fmt::Texture& to = out.emplace_back();
            texture.text("name", to.name, 256);
            std::array<std::uint16_t, 3> size{};
            texture.integers("size", size);
            to.width = size[0], to.height = size[1], to.bits = static_cast<std::uint8_t>(size[2]);
        }
        break;
    }
    return out;
}

// ---- Reading what another program has written -----------------------------------------------------------------------

class SkinReader {
public:
    SkinReader(gltf::ReadFile& file, const ReadOptions& options) : file_(file), options_(options) {}

    sh::Result<SkinModel> run() {
        note_lost_colours(file_, kInfoKey, options_.report);
        if (!read_bones() || !read_mesh() || !read_frames()) return sh::Result<SkinModel>::fail(error_);
        return sh::Result<SkinModel>::ok(std::move(model_));
    }

private:
    bool fail(std::string text) {
        error_ = std::move(text);
        return false;
    }
    void note(std::string text) {
        if (options_.report != nullptr) options_.report->note(std::move(text));
    }

    // Nodes between two joints count as part of the way from one to the other.
    int parent_joint(int node) const {
        for (int at = file_.nodes[static_cast<std::size_t>(node)].parent; at >= 0;
             at = file_.nodes[static_cast<std::size_t>(at)].parent) {
            if (bone_of_node_[static_cast<std::size_t>(at)] != -1) return at;
        }
        return -1;
    }

    bool read_bones() {
        const gltf::ReadSkin& skin = file_.skins.front();
        if (file_.skins.size() > 1) note("it has several skins; the first counts");
        if (skin.joints.empty() || skin.joints.size() > kMostBones) return fail("a model has 1 to 256 bones");
        bone_of_node_.assign(file_.nodes.size(), -1);
        for (const int joint : skin.joints) bone_of_node_[static_cast<std::size_t>(joint)] = -2;
        std::vector<std::vector<int>> children(file_.nodes.size() + 1);  // the last: without a parent
        for (const int joint : skin.joints) {
            const int parent = parent_joint(joint);
            children[parent < 0 ? file_.nodes.size() : static_cast<std::size_t>(parent)].push_back(joint);
        }
        // The numbers in the names keep the order of the brothers, which programs may change.
        for (std::vector<int>& list : children) {
            std::stable_sort(list.begin(), list.end(), [&](int a, int b) {
                const auto number = [&](int node) {
                    const int n = number_and_name(file_.nodes[static_cast<std::size_t>(node)].name).first;
                    return n < 0 ? 100'000 : n;
                };
                return number(a) < number(b);
            });
        }
        // File order: brothers together, then the children of each.
        std::vector<int> waiting = {-1};
        while (!waiting.empty()) {
            const int parent = waiting.front();
            waiting.erase(waiting.begin());
            for (const int joint : children[parent < 0 ? file_.nodes.size() : static_cast<std::size_t>(parent)]) {
                fmt::Bone& bone = model_.bones.emplace_back();
                bone.name = number_and_name(file_.nodes[static_cast<std::size_t>(joint)].name).second;
                bone.parent = parent < 0 ? std::int16_t{-1}
                                         : static_cast<std::int16_t>(bone_of_node_[static_cast<std::size_t>(parent)]);
                bone_of_node_[static_cast<std::size_t>(joint)] = static_cast<int>(model_.bones.size()) - 1;
                joints_.push_back(joint);
                waiting.push_back(joint);
            }
        }
        std::uint16_t number = 0;
        const auto count = [&](auto&& self, int parent) -> void {
            for (const int joint : children[parent < 0 ? file_.nodes.size() : static_cast<std::size_t>(parent)]) {
                const auto bone = static_cast<std::size_t>(bone_of_node_[static_cast<std::size_t>(joint)]);
                model_.bones[bone].number = ++number;
                const int named = number_and_name(file_.nodes[static_cast<std::size_t>(joint)].name).first;
                if (named >= 0 && named != number) {
                    note("the bone \"" + file_.nodes[static_cast<std::size_t>(joint)].name + "\" is number " +
                         std::to_string(number) + " for scripts");
                }
                self(self, joint);
            }
        };
        count(count, -1);
        return true;
    }

    SkinKind kind_of(const gltf::ReadMaterial& material, std::vector<std::string>& names,
                     std::vector<PictureSize>& sizes) {
        SkinKind kind;
        const std::vector<std::string> words = name_words(kind_words(material));
        std::string first = !words.empty() ? words[0] : std::string();
        for (std::size_t i = 1; i < words.size(); ++i) {
            if (words[i] == "add") {
                kind.translucent = true;
            } else if (words[i] == "face:1" || words[i] == "face:2") {
                kind.uv_group = words[i].back() - '0';
            } else {
                note("material \"" + material.name + "\": \"" + words[i] + "\" means nothing");
            }
        }
        if (first == kMirror) {
            kind.type = SkinPolygonType::Environment;
            return kind;
        }
        NamedLists lists(names, sizes, options_.find_picture, options_.report);
        kind.texture = lists.texture_of(file_, material, first);
        if (kind.texture >= 0) {
            kind.type = SkinPolygonType::TexturedGouraud;
        } else {
            kind.uv_group = 0;
        }
        return kind;
    }

    bool read_mesh() {
        const gltf::ReadSkin& skin = file_.skins.front();
        model_.textures = known_pictures(file_);
        std::vector<std::string> names = picture_names(model_.textures);
        std::vector<PictureSize> sizes;
        for (const fmt::Texture& texture : model_.textures) sizes.push_back({texture.width, texture.height});
        std::vector<SkinKind> kinds;
        for (const gltf::ReadMaterial& material : file_.materials) kinds.push_back(kind_of(material, names, sizes));
        add_new_pictures(names, sizes, model_.textures);
        kinds.emplace_back();  // of parts without a material

        // The vertices as they stand in the bones, at rest.
        std::vector<Matrix4> into;
        std::vector<double> scales;
        for (std::size_t i = 0; i < skin.joints.size(); ++i) {
            const Matrix4 world = widened(file_.nodes[static_cast<std::size_t>(skin.joints[i])].world);
            double scale = 1;
            rigid_of(world, &scale);
            into.push_back(i < skin.inverse_bind.size() ? widened(skin.inverse_bind[i])
                                                        : Matrix4{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1});
            scales.push_back(scale);
        }

        std::map<std::tuple<std::uint16_t, std::int32_t, std::int32_t, std::int32_t>, std::uint16_t> known;
        std::size_t shared = 0, cramped = 0;
        bool any = false;
        for (const gltf::ReadNode& node : file_.nodes) {
            if (node.mesh < 0) continue;
            if (node.skin != 0) {
                note("\"" + node.name + "\" has no bones and is left out");
                continue;
            }
            for (const gltf::ReadPrimitive& part : file_.meshes[static_cast<std::size_t>(node.mesh)].primitives) {
                any = true;
                const std::size_t n = part.vertices;
                const auto positions = file_.floats(part.positions), normals = file_.floats(part.normals),
                           uvs = file_.floats(part.texcoords), colours = file_.floats(part.colors),
                           numbers = file_.floats(part.colors1), joints = file_.floats(part.joints),
                           weights = file_.floats(part.weights);
                if (positions.size() != n * 3 || joints.size() != n * 4 || weights.size() != n * 4) {
                    return fail("\"" + node.name + "\": every vertex needs a bone");
                }
                const std::size_t colour_width = n != 0 && colours.size() >= n * 3 ? colours.size() / n : 0;
                const gltf::ReadMaterial* material =
                    part.material >= 0 ? &file_.materials[static_cast<std::size_t>(part.material)] : nullptr;
                const SkinKind& kind =
                    material != nullptr ? kinds[static_cast<std::size_t>(part.material)] : kinds.back();
                const bool textured = kind.type != SkinPolygonType::Gouraud;

                std::vector<std::uint16_t> vertex(n);
                std::vector<Vector3> normal(n);
                for (std::size_t v = 0; v < n; ++v) {
                    std::size_t best = 0;
                    for (std::size_t k = 1; k < 4; ++k) {
                        if (weights[v * 4 + k] > weights[v * 4 + best]) best = k;
                    }
                    constexpr float kAlone = 0.9f;
                    shared += weights[v * 4 + best] < kAlone;
                    const auto joint = static_cast<std::size_t>(std::max(joints[v * 4 + best], 0.0f));
                    if (joint >= into.size())
                        return fail("\"" + node.name + "\": a vertex has a bone that is not there");
                    const Matrix4& m = into[joint];
                    std::array<double, 3> at{};
                    for (std::size_t r = 0; r < 3; ++r) {
                        at[r] = (m[r] * positions[v * 3] + m[4 + r] * positions[v * 3 + 1] +
                                 m[8 + r] * positions[v * 3 + 2] + m[12 + r]) *
                                scales[joint];
                    }
                    const Vec3i p = to_units(at);
                    if (std::max({std::abs(p.x), std::abs(p.y), std::abs(p.z)}) > 32767) {
                        return fail("\"" + node.name + "\": a vertex lies more than 32767 units from its bone");
                    }
                    const auto bone =
                        static_cast<std::uint16_t>(bone_of_node_[static_cast<std::size_t>(skin.joints[joint])]);
                    if (known.size() >= kMostVertices) return fail("it has more than 65535 vertices");
                    const auto [it, fresh] =
                        known.try_emplace({bone, p.x, p.y, p.z}, static_cast<std::uint16_t>(known.size()));
                    if (fresh) {
                        model_.vertices.push_back({{static_cast<std::int16_t>(p.x), static_cast<std::int16_t>(p.y),
                                                    static_cast<std::int16_t>(p.z)},
                                                   bone});
                    }
                    vertex[v] = it->second;
                    if (normals.size() != n * 3) continue;
                    // At rest, in the space of the model: the light does not turn with the bones.
                    const Matrix4 world = widened(file_.nodes[static_cast<std::size_t>(skin.joints[joint])].world);
                    const Matrix4 whole = product(world, m);
                    for (std::size_t r = 0; r < 3; ++r) {
                        normal[v][r] = whole[r] * normals[v * 3] + whole[4 + r] * normals[v * 3 + 1] +
                                       whole[8 + r] * normals[v * 3 + 2];
                    }
                }
                for (std::size_t i = 0; i + 2 < part.indices.size(); i += 3) {
                    const std::array<std::size_t, 3> corner = {part.indices[i], part.indices[i + 2],
                                                               part.indices[i + 1]};
                    SkinPolygon& p = model_.polygons.emplace_back();
                    p.type = kind.type;
                    p.translucent = kind.translucent;
                    p.texture = static_cast<std::int16_t>(kind.texture);
                    p.uv_group = static_cast<std::uint16_t>(kind.uv_group);
                    std::array<std::array<float, 2>, 3> uv{};
                    std::array<float, 3> colour{}, number{};
                    for (std::size_t c = 0; c < 3; ++c) {
                        const std::size_t v = corner[c];
                        p.vertices[c] = vertex[v];
                        const double length = std::hypot(normal[v][0], normal[v][1], normal[v][2]);
                        const auto one = [&](double x) {
                            return static_cast<std::int16_t>(std::lround(length > 1e-6 ? x / length * 32767.0 : 0.0));
                        };
                        p.normals[c] = {one(normal[v][0]), one(-normal[v][1]), one(-normal[v][2])};
                        if (uvs.size() == n * 2) uv[c] = {uvs[v * 2], uvs[v * 2 + 1]};
                        for (std::size_t k = 0; k < 3; ++k) {
                            colour[k] += (colour_width != 0 ? colours[v * colour_width + k] : 1.0f) / 3.0f;
                            if (numbers.size() == n * 4) number[k] += numbers[v * 4 + k] * 255.0f / 3.0f;
                        }
                    }
                    const std::array<std::uint8_t*, 3> channels = {&p.colour.r, &p.colour.g, &p.colour.b};
                    for (std::size_t k = 0; k < 3; ++k) {
                        const float factor = material != nullptr ? material->base_color[k] : 1.0f;
                        *channels[k] = game_colour(colour[k] * factor, textured);
                        const int value = static_cast<int>(std::lround(number[k]));
                        if (numbers.size() == n * 4 &&
                            std::abs(std::min(value, textured ? 128 : 255) - *channels[k]) <= 2) {
                            *channels[k] = static_cast<std::uint8_t>(value);
                        }
                    }
                    if (kind.type == SkinPolygonType::TexturedGouraud) {
                        const PictureSize size = sizes[static_cast<std::size_t>(kind.texture)];
                        cramped += !to_texels(uv, size.width != 0 ? size : kUnknownSize, p.uv);
                    }
                }
            }
        }
        if (!any) return fail("there is no mesh with bones in it");
        if (model_.polygons.size() > kMostPolygons) return fail("it has more than 20000 triangles");
        if (shared != 0) {
            note(std::to_string(shared) + " vertices are shared by several bones; each goes with its strongest alone");
        }
        if (cramped != 0) {
            note("on " + std::to_string(cramped) + " triangles the picture repeats too often (256 texels at most)");
        }
        std::stable_sort(model_.polygons.begin(), model_.polygons.end(),
                         [](const SkinPolygon& a, const SkinPolygon& b) { return a.type < b.type; });
        return true;
    }

    // The value of a channel at a time.
    std::array<double, 4> sample(const gltf::ReadChannel& channel, float time) {
        const auto times = file_.floats(channel.times), values = file_.floats(channel.values);
        const std::size_t width = channel.path == gltf::AnimationPath::Rotation ? 4 : 3;
        const std::size_t stride = width * (channel.cubic ? 3 : 1), first = channel.cubic ? width : 0;
        std::array<double, 4> out{0, 0, 0, width == 4 ? 1.0 : 0.0};
        if (times.empty() || values.size() < times.size() * stride) return out;
        const auto next = static_cast<std::size_t>(std::upper_bound(times.begin(), times.end(), time) - times.begin());
        const std::size_t a = next == 0 ? 0 : next - 1, b = std::min(next, times.size() - 1);
        double share = a == b || channel.step ? 0.0 : double(time - times[a]) / double(times[b] - times[a]);
        double side = 1;
        if (width == 4) {
            double dot = 0;
            for (std::size_t k = 0; k < 4; ++k) dot += values[a * stride + first + k] * values[b * stride + first + k];
            side = dot < 0 ? -1 : 1;
        }
        double length = 0;
        for (std::size_t k = 0; k < width; ++k) {
            out[k] = values[a * stride + first + k] * (1 - share) + side * values[b * stride + first + k] * share;
            length += out[k] * out[k];
        }
        if (width == 4 && length > 1e-12) {
            for (double& v : out) v /= std::sqrt(length);
        }
        return out;
    }

    // Each frame: every bone seen from its parent.
    bool read_frames() {
        std::vector<std::vector<Rigid>> frames;
        std::vector<Matrix4> world(file_.nodes.size());
        std::vector<std::array<const gltf::ReadChannel*, 3>> channels(file_.nodes.size());
        std::vector<std::size_t> order;  // parents first
        const auto depth_first = [&](auto&& self, int parent) -> void {
            for (std::size_t i = 0; i < file_.nodes.size(); ++i) {
                if (file_.nodes[i].parent == parent) order.push_back(i), self(self, static_cast<int>(i));
            }
        };
        depth_first(depth_first, -1);
        bool scaled = false;
        const auto add_frame = [&](float time) {
            for (const std::size_t i : order) {
                const gltf::ReadNode& node = file_.nodes[i];
                std::array<float, 3> t = node.translation, s = node.scale;
                Quaternion q = {node.rotation[0], node.rotation[1], node.rotation[2], node.rotation[3]};
                const auto& own = channels[i];
                Matrix4 local;
                if (own[0] == nullptr && own[1] == nullptr && own[2] == nullptr) {
                    local = widened(node.local);
                } else {
                    const auto three = [&](const gltf::ReadChannel& channel) {
                        const auto v = sample(channel, time);
                        return std::array<float, 3>{static_cast<float>(v[0]), static_cast<float>(v[1]),
                                                    static_cast<float>(v[2])};
                    };
                    if (own[0] != nullptr) t = three(*own[0]);
                    if (own[1] != nullptr) q = sample(*own[1], time);
                    if (own[2] != nullptr) s = three(*own[2]);
                    local = matrix_of(t, q, s);
                }
                world[i] = node.parent < 0 ? local : product(world[static_cast<std::size_t>(node.parent)], local);
            }
            std::vector<Rigid>& frame = frames.emplace_back();
            std::vector<Rigid> whole;
            for (std::size_t b = 0; b < joints_.size(); ++b) {
                double scale = 1, rest = 1;
                whole.push_back(rigid_of(world[static_cast<std::size_t>(joints_[b])], &scale));
                rigid_of(widened(file_.nodes[static_cast<std::size_t>(joints_[b])].world), &rest);
                scaled = scaled || std::abs(scale - rest) > 0.01 * rest;
                const std::int16_t parent = model_.bones[b].parent;
                frame.push_back(parent < 0 ? whole[b] : relative(whole[static_cast<std::size_t>(parent)], whole[b]));
            }
        };
        for (const gltf::ReadAnimation& animation : file_.animations) {
            std::ranges::fill(channels, std::array<const gltf::ReadChannel*, 3>{});
            float first = 1e9f, last = -1e9f;
            for (const gltf::ReadChannel& channel : animation.channels) {
                const auto times = file_.floats(channel.times);
                if (channel.node < 0 || times.empty()) continue;
                first = std::min(first, times.front()), last = std::max(last, times.back());
                channels[static_cast<std::size_t>(channel.node)][static_cast<std::size_t>(channel.path)] = &channel;
            }
            if (last < first) continue;
            const auto count =
                static_cast<std::size_t>(std::lround(std::min((last - first) * kFramesPerSecond, 1e5f))) + 1;
            if (frames.size() + count > kMostFrames) return fail("it has more than 8192 frames");
            if (file_.animations.size() > 1) {
                note("the animation \"" + animation.name + "\" is the frames " + std::to_string(frames.size()) +
                     " to " + std::to_string(frames.size() + count - 1));
            }
            for (std::size_t i = 0; i < count; ++i) add_frame(first + static_cast<float>(i) / kFramesPerSecond);
        }
        std::ranges::fill(channels, std::array<const gltf::ReadChannel*, 3>{});
        if (frames.empty()) add_frame(0);
        if (scaled) note("bones change their size in the animation; the game cannot do that");
        pack(frames);
        return true;
    }

    void pack(const std::vector<std::vector<Rigid>>& frames) {
        std::size_t offset = 0;
        for (std::size_t b = 0; b < model_.bones.size(); ++b) {
            fmt::Bone& bone = model_.bones[b];
            const Vector3& start = frames.front()[b].at;
            bone.fixed_translation = std::ranges::all_of(frames, [&](const std::vector<Rigid>& frame) {
                constexpr double kStill = 1.0;
                const Vector3& at = frame[b].at;
                return std::abs(at[0] - start[0]) < kStill && std::abs(at[1] - start[1]) < kStill &&
                       std::abs(at[2] - start[2]) < kStill;
            });
            const auto whole = [](double v) {
                return static_cast<std::int16_t>(std::lround(std::clamp(v, -32768.0, 32767.0)));
            };
            bone.translation = {whole(start[0]), whole(start[1]), whole(start[2])};
            bone.frame_offset = static_cast<std::uint16_t>(offset);
            offset += bone.fixed_translation ? 4 : 8;
        }
        model_.frame_bytes = static_cast<std::int32_t>(offset);
        model_.frame_count = static_cast<std::int32_t>(frames.size());
        model_.frames.assign(offset * frames.size(), 0);
        bool too_far = false;
        for (std::size_t b = 0; b < model_.bones.size(); ++b) {
            const fmt::Bone& bone = model_.bones[b];
            std::array<std::int32_t, 3> before{};
            for (std::size_t f = 0; f < frames.size(); ++f) {
                std::uint8_t* out = &model_.frames[f * offset + bone.frame_offset];
                const auto angles = angles_of(frames[f][b].turn, f == 0 ? nullptr : &before);
                before = angles;
                // rx, -ry and -rz: the upper 8 bits, then the lower ones together. [8004EDD0]
                const std::array<std::int32_t, 3> stored = {angles[0], -angles[1], -angles[2]};
                for (std::size_t k = 0; k < 3; ++k) out[k] = static_cast<std::uint8_t>(stored[k] >> 4);
                out[3] = static_cast<std::uint8_t>((stored[0] >> 1 & 7) | (stored[1] >> 1 & 7) << 3 |
                                                   (stored[2] >> 2 & 3) << 6);
                if (bone.fixed_translation) continue;
                constexpr std::array<int, 3> kMostShift = {3, 7, 7}, kShiftAt = {0, 2, 5};
                std::uint8_t shifts = 0;
                for (std::size_t k = 0; k < 3; ++k) {
                    int shift = 0;
                    const auto steps = [&] { return std::lround(frames[f][b].at[k] / (8 << shift)); };
                    while (shift < kMostShift[k] && (steps() < -128 || steps() > 127)) ++shift;
                    too_far = too_far || steps() < -128 || steps() > 127;
                    out[4 + k] = static_cast<std::uint8_t>(std::clamp(steps(), -128L, 127L));
                    shifts = static_cast<std::uint8_t>(shifts | shift << kShiftAt[k]);
                }
                out[7] = shifts;
            }
        }
        if (too_far) note("a bone moves farther than the frames can hold (8128 units along x); it stops there");
    }

    gltf::ReadFile& file_;
    const ReadOptions& options_;
    SkinModel model_;
    std::vector<int> bone_of_node_, joints_;
    std::string error_;
};

}  // namespace

sh::Result<std::vector<std::uint8_t>> write_skin_model(const SkinModel& model, const WriteOptions& options) {
    if (model.bones.empty()) return sh::Result<std::vector<std::uint8_t>>::fail("the model has no bones");
    gltf::Document document;
    document.scene_name = options.name;
    // Node 0 is the model, 1.. the bones, the last the mesh.
    document.nodes.resize(model.bones.size() + 2);
    document.scene_roots = {0};
    gltf::Node& root = document.nodes.front();
    root.name = options.name;
    root.extras = "{" + sh::json::quote(kInfoKey) + ":" + sh::json::quote(info_text(model)) + "}";

    gltf::Skin skin;
    skin.name = options.name;
    std::vector<Rigid> stand(model.bones.size());
    for (std::size_t i = 0; i < model.bones.size(); ++i) {
        const fmt::Bone& bone = model.bones[i];
        const Vec3s& t = bone.translation;
        const BoneKey key = model.frame_count > 0 ? model.key(0, i) : BoneKey{0, 0, 0, t.x, t.y, t.z};
        gltf::Node& node = document.nodes[i + 1];
        node.name = node_name(bone);
        const Quaternion q = rotation_of(key);
        node.rotation = {static_cast<float>(q[0]), static_cast<float>(q[1]), static_cast<float>(q[2]),
                         static_cast<float>(q[3])};
        node.translation = to_metres({key.tx, key.ty, key.tz});
        document.nodes[bone.parent < 0 ? 0 : static_cast<std::size_t>(bone.parent) + 1].children.push_back(
            static_cast<int>(i) + 1);
        skin.joints.push_back(static_cast<int>(i) + 1);
    }
    // Where the bones stand, from the numbers that the nodes give other programs.
    std::vector<std::size_t> order(model.bones.size());
    for (std::size_t i = 0; i < order.size(); ++i) order[model.bones[i].number - 1u] = i;
    std::vector<Matrix4> world(model.bones.size());
    for (const std::size_t i : order) {
        const gltf::Node& node = document.nodes[i + 1];
        const Matrix4 local =
            matrix_of(node.translation, rotation_of(model.frame_count > 0 ? model.key(0, i) : BoneKey{}), node.scale);
        const std::int16_t parent = model.bones[i].parent;
        world[i] = parent < 0 ? local : product(world[static_cast<std::size_t>(parent)], local);
        stand[i] = rigid_of(world[i]);
    }
    for (const Matrix4& m : world) {
        std::array<float, 16> inverse{};
        for (std::size_t r = 0; r < 3; ++r) {
            double at = 0;
            for (std::size_t c = 0; c < 3; ++c) {
                inverse[c * 4 + r] = static_cast<float>(m[r * 4 + c]);
                at -= m[r * 4 + c] * m[12 + c];
            }
            inverse[12 + r] = static_cast<float>(at);
        }
        inverse[15] = 1;
        skin.inverse_bind.push_back(inverse);
    }
    document.skins.push_back(std::move(skin));

    // The mesh, by material.
    const std::vector<std::string> names = picture_names(model.textures);
    std::map<SkinKind, std::vector<std::size_t>> groups;
    for (std::size_t i = 0; i < model.polygons.size(); ++i) {
        const SkinPolygon& p = model.polygons[i];
        groups[{p.type, p.texture, p.uv_group, p.translucent}].push_back(i);
    }
    gltf::Mesh mesh;
    mesh.name = options.name;
    mesh.shared_vertices = true;
    gltf::Primitive shared;
    std::map<int, int> textures;
    using Key = std::array<std::int32_t, 10>;
    std::map<Key, std::uint32_t> known;
    for (const auto& [kind, members] : groups) {
        if (kind.type == SkinPolygonType::TexturedGouraud &&
            (kind.texture < 0 || static_cast<std::size_t>(kind.texture) >= model.textures.size())) {
            return sh::Result<std::vector<std::uint8_t>>::fail("a polygon without a texture");
        }
        gltf::Material material;
        material.name = kind_name(kind, names);
        material.extras = "{\"blasto\":" + sh::json::quote(material.name) + "}";
        PictureSize size = kUnknownSize;
        if (kind.type == SkinPolygonType::TexturedGouraud) {
            const auto index = static_cast<std::size_t>(kind.texture);
            size = {model.textures[index].width, model.textures[index].height};
            const auto [it, fresh] = textures.try_emplace(kind.texture, static_cast<int>(document.textures.size()));
            if (fresh) document.textures.push_back({options.texture_folder + names[index] + ".png", true});
            material.texture = it->second;
            material.alpha_mode = gltf::AlphaMode::Mask;
            material.alpha_cutoff = 0.25f;
        }
        if (kind.type == SkinPolygonType::Environment) material.metallic = 1, material.roughness = 0.2f;
        if (kind.translucent) material.alpha_mode = gltf::AlphaMode::Blend;
        gltf::Primitive part;
        part.material = static_cast<int>(document.materials.size());
        document.materials.push_back(std::move(material));
        const bool textured = kind.type != SkinPolygonType::Gouraud;
        for (const std::size_t number : members) {
            const SkinPolygon& p = model.polygons[number];
            for (const std::size_t c : {0u, 2u, 1u}) {
                const Vec3s& n = p.normals[c];
                const Key key = {p.vertices[c],
                                 n.x,
                                 n.y,
                                 n.z,
                                 p.uv[c].u,
                                 p.uv[c].v,
                                 p.colour.r << 16 | p.colour.g << 8 | p.colour.b,
                                 kind.texture,
                                 static_cast<std::int32_t>(kind.type),
                                 0};
                const auto [it, fresh] = known.try_emplace(key, static_cast<std::uint32_t>(known.size()));
                part.indices.push_back(it->second);
                if (!fresh) continue;
                const fmt::SkinVertex& vertex = model.vertices[p.vertices[c]];
                const Rigid& bone = stand[vertex.bone];
                const Vector3 at =
                    apply(bone.turn, {double(vertex.position.x), double(vertex.position.y), double(vertex.position.z)});
                constexpr double kMetre = kUnitsPerMetre;
                shared.positions.insert(shared.positions.end(), {static_cast<float>((at[0] + bone.at[0]) / kMetre),
                                                                 static_cast<float>(-(at[1] + bone.at[1]) / kMetre),
                                                                 static_cast<float>(-(at[2] + bone.at[2]) / kMetre)});
                const float length = std::sqrt(float(n.x) * n.x + float(n.y) * n.y + float(n.z) * n.z);
                if (length > 0) {
                    shared.normals.insert(shared.normals.end(), {n.x / length, -n.y / length, -n.z / length});
                } else {
                    shared.normals.insert(shared.normals.end(), {0.0f, 1.0f, 0.0f});
                }
                shared.texcoords.push_back((static_cast<float>(p.uv[c].u) + 0.5f) / static_cast<float>(size.width));
                shared.texcoords.push_back((static_cast<float>(p.uv[c].v) + 0.5f) / static_cast<float>(size.height));
                shared.colors16.insert(shared.colors16.end(),
                                       {shown_colour(p.colour.r, textured), shown_colour(p.colour.g, textured),
                                        shown_colour(p.colour.b, textured), 65535});
                shared.colors1.insert(shared.colors1.end(), {p.colour.r, p.colour.g, p.colour.b, 255});
                shared.joints.insert(shared.joints.end(), {vertex.bone, 0, 0, 0});
                shared.weights.insert(shared.weights.end(), {1.0f, 0.0f, 0.0f, 0.0f});
            }
        }
        mesh.primitives.push_back(std::move(part));
    }
    gltf::Node& body = document.nodes.back();
    body.name = options.name + " mesh";
    if (!mesh.primitives.empty()) {
        gltf::Primitive& front = mesh.primitives.front();
        shared.indices = std::move(front.indices);
        shared.material = front.material;
        front = std::move(shared);
        document.meshes.push_back(std::move(mesh));
        body.mesh = 0;
        body.skin = 0;
    }
    document.nodes.front().children.push_back(static_cast<int>(document.nodes.size()) - 1);

    if (model.frame_count > 0) {
        gltf::Animation animation;
        animation.name = "frames";
        std::vector<float> times;
        for (std::int32_t f = 0; f < model.frame_count; ++f) times.push_back(static_cast<float>(f) / kFramesPerSecond);
        for (std::size_t b = 0; b < model.bones.size(); ++b) {
            gltf::AnimationSampler turn, move;
            turn.input = times;
            turn.packed_rotation = true;
            Quaternion before = {0, 0, 0, 1};
            for (std::int32_t f = 0; f < model.frame_count; ++f) {
                const BoneKey key = model.key(f, b);
                Quaternion q = rotation_of(key);
                // The shorter way between two keys.
                const double dot = q[0] * before[0] + q[1] * before[1] + q[2] * before[2] + q[3] * before[3];
                if (dot < 0) q = {-q[0], -q[1], -q[2], -q[3]};
                before = q;
                for (const double v : q) turn.output.push_back(static_cast<float>(v));
                if (model.bones[b].fixed_translation) continue;
                const std::array<float, 3> t = to_metres({key.tx, key.ty, key.tz});
                move.output.insert(move.output.end(), t.begin(), t.end());
            }
            const int node = static_cast<int>(b) + 1;
            animation.channels.push_back(
                {static_cast<int>(animation.samplers.size()), node, gltf::AnimationPath::Rotation});
            animation.samplers.push_back(std::move(turn));
            if (model.bones[b].fixed_translation) continue;
            move.input = times;
            animation.channels.push_back(
                {static_cast<int>(animation.samplers.size()), node, gltf::AnimationPath::Translation});
            animation.samplers.push_back(std::move(move));
        }
        document.animations.push_back(std::move(animation));
    }
    document.blobs.push_back(exact_blob(exact_of(model)));
    auto glb = gltf::write_glb(document);
    if (glb) seal(glb.value());
    return glb;
}

sh::Result<SkinModel> read_skin_model(fmt::Bytes glb, const ReadOptions& options) {
    using Out = sh::Result<SkinModel>;
    if (const fmt::Bytes exact = exact_numbers(glb); !exact.empty()) {
        if (!has_skin(glb)) return Out::fail("it has no bones");
        if (options.report != nullptr) options.report->exact = true;
        return read_exact(exact);
    }
    const auto file = gltf::ReadFile::open(glb);
    if (!file) return Out::fail(file.error());
    if (file.value()->skins.empty()) return Out::fail("it has no bones");
    return SkinReader(*file.value(), options).run();
}

bool has_skin(fmt::Bytes glb) {
    const auto chunks = sh::gltf::glb_chunks(glb);
    const std::string_view json(reinterpret_cast<const char*>(chunks.json.data()), chunks.json.size());
    constexpr std::string_view kKey = "\"skins\"";
    for (std::size_t at = json.find(kKey); at != std::string_view::npos; at = json.find(kKey, at + 1)) {
        const std::size_t next = json.find_first_not_of(" \t\r\n", at + kKey.size());
        if (next != std::string_view::npos && json[next] == ':') return true;
    }
    return false;
}

}  // namespace blasto::open
