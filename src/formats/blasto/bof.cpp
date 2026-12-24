#include "formats/blasto/bof.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <numbers>

namespace blasto::fmt {
namespace {

constexpr std::uint32_t kMagic = 0x0BADCAFE;
constexpr std::int32_t kVersion = 0x103;
constexpr std::int64_t kHeaderBytes = 0xA0;
constexpr std::int64_t kBoneBytes = 28;
constexpr std::int64_t kVertexBytes = 12;
constexpr std::size_t kPaletteWords = 256;  // stored for 4-bit textures too
constexpr std::int32_t kMaxBones = 256;
constexpr std::int32_t kMaxPolygons = 20000;
constexpr std::int32_t kMaxTextures = 64;
constexpr std::uint8_t kLastSibling = 0xFF;
constexpr std::uint8_t kFixedTranslation = 1;
constexpr std::int16_t kUnlinked = -2;

constexpr std::array<SkinPolygonType, 3> kTypes = {SkinPolygonType::Gouraud, SkinPolygonType::TexturedGouraud,
                                                   SkinPolygonType::Environment};

std::int64_t polygon_bytes(SkinPolygonType type) { return type == SkinPolygonType::TexturedGouraud ? 56 : 36; }

Vec3s read_vector(const DataView& view, std::int64_t at) { return {view.i16(at), view.i16(at + 2), view.i16(at + 4)}; }

class Parser {
public:
    explicit Parser(Bytes file) : view_(file) {}

    sh::Result<SkinModel> run() {
        if (!view_.has(0, kHeaderBytes) || view_.u32(0) != kMagic) {
            return fail("not a BOF file");
        }
        const std::int32_t version = view_.i32(0x0C);
        if (version != kVersion) {
            return fail("version " + std::to_string(version >> 8) + "." + std::to_string(version & 0xFF) +
                        " is not supported");
        }
        model_.frame_count = view_.i32(0x08);
        model_.frame_bytes = view_.i32(0x10);
        model_.frames_at = view_.i32(0x98);
        if (model_.frame_count < 0 || model_.frame_bytes < 0) {
            return fail("bad frame counts");
        }
        if (!read_bones() || !read_polygons() || !read_textures()) {
            return fail(error_);
        }
        const Bytes frames =
            view_.slice(model_.frames_at, std::int64_t{model_.frame_count} * std::int64_t{model_.frame_bytes});
        model_.frames.assign(frames.begin(), frames.end());
        if (view_.overrun()) {
            return fail("truncated");
        }
        return sh::Result<SkinModel>::ok(std::move(model_));
    }

private:
    static sh::Result<SkinModel> fail(const std::string& message) {
        return sh::Result<SkinModel>::fail("BOF: " + message);
    }

    bool read_bones() {
        const std::int32_t count = view_.i32(0x04);
        const std::int64_t bones_at = view_.i32(0x9C);
        if (count <= 0 || count > kMaxBones || !view_.has(bones_at, count * kBoneBytes)) {
            error_ = std::to_string(count) + " bones";
            return false;
        }
        for (std::int32_t i = 0; i < count; ++i) {
            const std::int64_t at = bones_at + i * kBoneBytes;
            Bone bone;
            bone.frame_offset = view_.u16(at);
            bone.fixed_translation = (view_.u8(at + 7) & kFixedTranslation) != 0;
            bone.name = view_.text(at + 8, 4);
            bone.translation = read_vector(view_, at + 0x0C);
            bone.parent = kUnlinked;
            const std::int32_t key_end = bone.frame_offset + (bone.fixed_translation ? 4 : 8);
            if (model_.frame_count > 0 && key_end > model_.frame_bytes) {
                error_ = "bone " + std::to_string(i) + " lies outside a frame";
                return false;
            }
            model_.bones.push_back(std::move(bone));
        }
        return link(bones_at, 0, -1);
    }

    // Numbers a chain of siblings and their children, and reads the vertices in the same order.
    bool link(std::int64_t bones_at, std::size_t index, std::int16_t parent) {
        for (;; ++index) {
            if (index >= model_.bones.size() || model_.bones[index].parent != kUnlinked) {
                error_ = "the bones do not form a tree";
                return false;
            }
            const std::int64_t at = bones_at + static_cast<std::int64_t>(index) * kBoneBytes;
            Bone& bone = model_.bones[index];
            bone.parent = parent;
            bone.number = ++numbered_;
            if (!read_vertices(view_.i32(0x94) + std::int64_t{view_.u16(at + 2)}, static_cast<std::uint16_t>(index))) {
                return false;
            }
            const std::uint16_t child = view_.u16(at + 4);
            if (child != 0 && !link(bones_at, child, static_cast<std::int16_t>(index))) {
                return false;
            }
            if (view_.u8(at + 6) == kLastSibling) {
                return true;
            }
        }
    }

    bool read_vertices(std::int64_t at, std::uint16_t bone) {
        const std::int32_t count = view_.i32(at);
        if (count < 0 || !view_.has(at + 4, count * kVertexBytes)) {
            error_ = "bad vertices of bone " + std::to_string(bone);
            return false;
        }
        for (std::int32_t i = 0; i < count; ++i) {
            const std::int64_t vertex = at + 4 + i * kVertexBytes;
            vertex_of_slot_[view_.u16(vertex + 8)] = static_cast<std::uint16_t>(model_.vertices.size());
            model_.vertices.push_back({read_vector(view_, vertex), bone});
        }
        return true;
    }

    bool read_polygons() {
        std::int64_t at = view_.i32(0x90);
        for (std::int64_t t = 0; t < 20; ++t) {
            const std::int32_t count = view_.i32(0x18 + t * 4);
            const auto type = static_cast<SkinPolygonType>(t);
            if (count == 0) {
                continue;
            }
            if (std::find(kTypes.begin(), kTypes.end(), type) == kTypes.end() || count < 0 || count > kMaxPolygons) {
                error_ = std::to_string(count) + " polygons of type " + std::to_string(t);
                return false;
            }
            for (std::int32_t i = 0; i < count; ++i, at += polygon_bytes(type)) {
                if (!read_polygon(at, type)) {
                    return false;
                }
            }
        }
        return true;
    }

    bool read_polygon(std::int64_t at, SkinPolygonType type) {
        SkinPolygon polygon;
        polygon.type = type;
        for (std::size_t i = 0; i < 3; ++i) {
            const auto step = static_cast<std::int64_t>(i);
            const auto slot = vertex_of_slot_.find(view_.u16(at + step * 2));
            if (slot == vertex_of_slot_.end()) {
                ++model_.dropped_polygons;  // PEARCG.BOF has one, left over from its shadow
                return true;
            }
            polygon.vertices[i] = slot->second;
            polygon.normals[i] = read_vector(view_, at + 0x08 + step * 8);
        }
        polygon.colour = {view_.u8(at + 0x20), view_.u8(at + 0x21), view_.u8(at + 0x22)};
        polygon.translucent = (view_.u8(at + 0x23) & 0x80) != 0;
        if (type == SkinPolygonType::TexturedGouraud) {
            for (std::size_t i = 0; i < 3; ++i) {
                const auto step = static_cast<std::int64_t>(i);
                polygon.uv[i] = {view_.u8(at + 0x24 + step * 2), view_.u8(at + 0x25 + step * 2)};
            }
            polygon.texture = view_.i16(at + 0x2A);
            polygon.uv_group = view_.u16(at + 0x36);
            if (polygon.texture < 0 || polygon.texture >= view_.i32(0x68)) {
                error_ = "a polygon without a texture";
                return false;
            }
        }
        model_.polygons.push_back(polygon);
        return true;
    }

    bool read_textures() {
        const std::int32_t count = view_.i32(0x68);
        const std::int64_t headers_at = view_.i32(0x6C);
        if (count < 0 || count > kMaxTextures) {
            error_ = std::to_string(count) + " textures";
            return false;
        }
        for (std::int32_t i = 0; i < count; ++i) {
            const std::int64_t header_at = headers_at + i * kEmbeddedTextureHeaderBytes;
            const EmbeddedTextureHeader header = read_embedded_header(view_, header_at);
            auto texture = read_embedded_texture(view_, header, header_at + header.offset, kPaletteWords, nullptr);
            if (!texture) {
                error_ = "texture " + std::to_string(i) + ": " + texture.error();
                return false;
            }
            if (header.bits == 4) {
                texture.value().palettes[0].resize(16);
            }
            model_.textures.push_back(std::move(texture.value()));
        }
        return true;
    }

    DataView view_;
    SkinModel model_;
    std::map<std::uint16_t, std::uint16_t> vertex_of_slot_;
    std::uint16_t numbered_ = 0;
    std::string error_;
};

using Matrix3 = std::array<std::array<float, 3>, 3>;

Matrix3 multiply(const Matrix3& a, const Matrix3& b) {
    Matrix3 out{};
    for (std::size_t r = 0; r < 3; ++r) {
        for (std::size_t c = 0; c < 3; ++c) {
            out[r][c] = a[r][0] * b[0][c] + a[r][1] * b[1][c] + a[r][2] * b[2][c];
        }
    }
    return out;
}

// PsyQ RotMatrixZYX: Rz * Ry * Rx with the usual right-handed axis rotations.
Matrix3 rotation_zyx(const BoneKey& key) {
    const auto radians = [](std::int32_t angle) {
        return static_cast<float>(angle) * (2.0f * std::numbers::pi_v<float> / 4096.0f);
    };
    const float sx = std::sin(radians(key.rx));
    const float cx = std::cos(radians(key.rx));
    const float sy = std::sin(radians(key.ry));
    const float cy = std::cos(radians(key.ry));
    const float sz = std::sin(radians(key.rz));
    const float cz = std::cos(radians(key.rz));
    const Matrix3 rx = {{{1, 0, 0}, {0, cx, -sx}, {0, sx, cx}}};
    const Matrix3 ry = {{{cy, 0, sy}, {0, 1, 0}, {-sy, 0, cy}}};
    const Matrix3 rz = {{{cz, -sz, 0}, {sz, cz, 0}, {0, 0, 1}}};
    return multiply(multiply(rz, ry), rx);
}

}  // namespace

sh::Result<SkinModel> parse_bof(Bytes file) { return Parser(file).run(); }

BoneKey SkinModel::key(std::int32_t frame, std::size_t bone) const {
    const Bone& b = bones[bone];
    const DataView view(frames);
    const std::int64_t at = std::int64_t{frame} * frame_bytes + b.frame_offset;
    const std::uint8_t low_angles = view.u8(at + 3);
    BoneKey key;
    key.rx = view.i8(at) * 16 | (low_angles & 7) << 1;
    key.ry = -(view.i8(at + 1) * 16 | (low_angles >> 3 & 7) << 1);
    key.rz = -(view.i8(at + 2) * 16 | (low_angles >> 6) << 2);
    if (b.fixed_translation) {
        key.tx = b.translation.x;
        key.ty = b.translation.y;
        key.tz = b.translation.z;
        return key;
    }
    const std::uint8_t shifts = view.u8(at + 7);
    key.tx = view.i8(at + 4) * (1 << ((shifts & 3) + 3));
    key.ty = view.i8(at + 5) * (1 << ((shifts >> 2 & 7) + 3));
    key.tz = view.i8(at + 6) * (1 << ((shifts >> 5) + 3));
    return key;
}

BoneKey interpolate(const BoneKey& a, const BoneKey& b, std::int32_t fraction) {
    const auto mix = [fraction](std::int32_t from, std::int32_t to) { return from + ((to - from) * fraction >> 8); };
    return {mix(a.rx, b.rx), mix(a.ry, b.ry), mix(a.rz, b.rz), mix(a.tx, b.tx), mix(a.ty, b.ty), mix(a.tz, b.tz)};
}

std::vector<BoneTransform> pose(const SkinModel& model, std::int32_t frame_a, std::int32_t frame_b,
                                std::int32_t fraction, int root_motion_bone) {
    std::vector<BoneTransform> out(model.bones.size());
    std::vector<std::size_t> order(model.bones.size());
    for (std::size_t i = 0; i < order.size(); ++i) {
        order[model.bones[i].number - 1u] = i;
    }
    for (std::size_t i : order) {
        BoneKey key = interpolate(model.key(frame_a, i), model.key(frame_b, i), fraction);
        if (static_cast<int>(i) == root_motion_bone) {
            key.ry = 0;
            key.tx = 0;
            key.tz = 0;
        }
        const std::array<float, 3> offset = {static_cast<float>(key.tx), static_cast<float>(key.ty),
                                             static_cast<float>(key.tz)};
        const Matrix3 rotation = rotation_zyx(key);
        const std::int16_t parent = model.bones[i].parent;
        if (parent < 0) {
            out[i] = {rotation, offset};
            continue;
        }
        const BoneTransform& p = out[static_cast<std::size_t>(parent)];
        out[i].rotation = multiply(p.rotation, rotation);
        for (std::size_t r = 0; r < 3; ++r) {
            out[i].translation[r] = p.rotation[r][0] * offset[0] + p.rotation[r][1] * offset[1] +
                                    p.rotation[r][2] * offset[2] + p.translation[r];
        }
    }
    return out;
}

}  // namespace blasto::fmt
