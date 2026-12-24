#include "game/actors/actors.h"
#include "game/actors/skeleton.h"

#include <algorithm>

// Meshes that belong to one actor: a model frozen in its pose, tinted, broken apart.
namespace blasto {
namespace {

constexpr u32 pack(u8 r, u8 g, u8 b) { return r | static_cast<u32>(g) << 8 | static_cast<u32>(b) << 16; }
constexpr u32 pack(const fmt::Rgb8& c) { return pack(c.r, c.g, c.b); }

// DPCT of the GTE with black as the far colour: 0x1000 = black.
u32 fade(u32 color, s32 amount) {
    u32 out = 0;
    for (int shift = 0; shift < 24; shift += 8) {
        const s32 channel = static_cast<s32>(color >> shift & 0xFF);
        const s32 mac = ((channel << 16) - (channel << 4) * amount) >> 12;
        out |= static_cast<u32>(std::clamp(mac >> 4, 0, 255)) << shift;
    }
    return out;
}

// The random numbers of the pieces: every step begins with the same ones, so each piece keeps its direction.
class PieceRandom {
public:
    s32 next(s32 mask) {
        state_ += (state_ >> 3) + 6 + static_cast<s32>(0xF0F0F0F0);
        return state_ & mask;
    }

private:
    s32 state_ = 0x12345678;
};

void move(OwnMesh::Triangle& piece, s32 x, s32 y, s32 z) {
    for (Vec3s& corner : piece.corners) {
        corner.x = static_cast<s16>(corner.x + x);
        corner.y = static_cast<s16>(corner.y + y);
        corner.z = static_cast<s16>(corner.z + z);
    }
}

}  // namespace

OwnMesh ActorSystem::mesh_of(const fmt::StaticModel& model) {
    OwnMesh mesh;
    for (const fmt::StaticPolygon& polygon : model.polygons) {
        if (!polygon.visible || polygon.type == fmt::PolygonType::Water) continue;
        OwnMesh::Triangle& piece = mesh.triangles.emplace_back();
        piece.corners = polygon.vertices;
        for (std::size_t i = 0; i < 3; ++i) {
            piece.colors[i] = pack(polygon.colours[i]);
            piece.uv[2 * i] = polygon.uv[i].u;
            piece.uv[2 * i + 1] = polygon.uv[i].v;
        }
        piece.texture = fmt::is_textured(polygon.type) ? polygon.texture : s16{-1};
        piece.translucent = polygon.translucent ? 1 : 0;
    }
    return mesh;
}

const OwnMesh* ActorSystem::own_mesh(EntityRef ref) const {
    const auto it = own_meshes_.find(ref.id);
    return it != own_meshes_.end() ? &it->second : nullptr;
}

OwnMesh* ActorSystem::editable_mesh(Actor& actor) {
    if (const auto it = own_meshes_.find(actor.self.id); it != own_meshes_.end()) return &it->second;
    const Model* model = world_.model(actor.model);
    if (model == nullptr) return nullptr;
    if (const auto it = own_meshes_.find(model->self.id); it != own_meshes_.end()) return &it->second;
    const ModelData data = this->data(*model);
    return data.rigid != nullptr ? &(own_meshes_[model->self.id] = mesh_of(*data.rigid)) : nullptr;
}

void ActorSystem::freeze_pose(Actor& actor) {
    if (own_meshes_.contains(actor.self.id)) return;
    actor.no_object_collision = -1;
    actor.draw_depth_offset = -0x40;
    const fmt::SkinModel* own = data(actor).skin;
    if (own == nullptr) return;
    const fmt::SkinModel* skin = own;
    if (const Model* borrowed = world_.model(actor.skin_model)) {
        if (const fmt::SkinModel* other = data(*borrowed).skin) skin = other;
    }
    const std::vector<Matrix> pose = actor_pose(world_, actor, Matrix::identity());
    OwnMesh mesh;
    // The coloured polygons first: the pieces take their random numbers in this order.
    for (const bool textured : {false, true}) {
        for (const fmt::SkinPolygon& polygon : skin->polygons) {
            if ((polygon.type == fmt::SkinPolygonType::TexturedGouraud) != textured) continue;
            OwnMesh::Triangle& piece = mesh.triangles.emplace_back();
            for (std::size_t i = 0; i < 3; ++i) {
                const fmt::SkinVertex& vertex = skin->vertices[polygon.vertices[i]];
                const Vec3i at = vertex.bone < pose.size() ? transform(pose[vertex.bone], vertex.position) : Vec3i{};
                piece.corners[i] = {static_cast<s16>(at.x), static_cast<s16>(at.y), static_cast<s16>(at.z)};
                piece.colors[i] = pack(polygon.colour);
                piece.uv[2 * i] = polygon.uv[i].u;
                piece.uv[2 * i + 1] = polygon.uv[i].v;
            }
            piece.texture = textured ? polygon.texture : s16{-1};
            piece.translucent = polygon.translucent ? 1 : 0;
        }
    }
    own_meshes_[actor.self.id] = std::move(mesh);
}

void ActorSystem::restore_mesh(Actor& actor) {
    own_meshes_.erase(actor.self.id);
    actor.draw_depth_offset = 0;
}

void ActorSystem::tint_mesh(Actor& actor, s32 r, s32 g, s32 b, s32 blend) {
    OwnMesh* mesh = editable_mesh(actor);
    if (mesh == nullptr) return;
    for (OwnMesh::Triangle& piece : mesh->triangles) {
        if (blend != 0) piece.translucent = 1;
        if (blend != 2) piece.colors.fill(pack(static_cast<u8>(r), static_cast<u8>(g), static_cast<u8>(b)));
    }
}

bool ActorSystem::shatter(Actor& actor, s32 mode, s32 speed, s32 floor_or_x, s32 z) {
    OwnMesh* mesh = editable_mesh(actor);
    if (mesh == nullptr) return true;
    enum Mode : s32 { kScatter = 0, kFall = 1, kBlow = 2, kScatterAndFade = 3 };
    const s32 dark = std::clamp(wrap_mul(speed, mode == kBlow ? 16 : 4), 0, 0x1000);
    Vec3i wind;
    if (mode == kBlow) {
        wind = apply_rotation(transpose(rot_matrix(actor.rot)), {static_cast<s16>(floor_or_x), 0, static_cast<s16>(z)});
    }
    PieceRandom random;
    bool done = true;
    for (OwnMesh::Triangle& piece : mesh->triangles) {
        if (mode == kBlow || mode == kScatterAndFade) {
            for (u32& color : piece.colors) color = fade(color, dark);
        }
        if (mode == kScatter || mode == kScatterAndFade) {
            const s32 x = random.next(0xFF) - 0x80;
            const s32 y = random.next(0xFF) + speed - 0x80;
            move(piece, x, y, random.next(0xFF) - 0x80);
        } else if (mode == kFall) {
            move(piece, 0, random.next(0x7F) + speed, 0);
            for (Vec3s& corner : piece.corners) {
                if (corner.y > floor_or_x) {
                    corner.y = static_cast<s16>(floor_or_x);
                } else {
                    done = false;
                }
            }
        } else if (mode == kBlow) {
            move(piece, wind.x, random.next(0x3F) + speed - 0x10, wind.z);
        }
    }
    return done;
}

}  // namespace blasto
