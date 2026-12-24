#include "game/actors/draw_state.h"

#include "game/actors/skeleton.h"

#include <cmath>

namespace blasto {
namespace {

constexpr float kOne = 4096.f;
// A place further away than this after one tick is another place, not a movement.
constexpr float kLongestStep = 2000.f;
constexpr s32 kHighestWater = 100000;  // more is "no water"
constexpr s32 kSenseWater = 0x80;      // SenseFlag: water_y is kept up to date

Transform to_transform(const Matrix& m) {
    Transform out;
    for (std::size_t r = 0; r < 3; ++r) {
        for (std::size_t c = 0; c < 3; ++c) out.rotation[r][c] = static_cast<float>(m.m[r][c]) / kOne;
    }
    out.translation = {static_cast<float>(m.t.x), static_cast<float>(m.t.y), static_cast<float>(m.t.z)};
    return out;
}

Matrix own_rotation(const Actor& actor) {
    Matrix m = actor.rotation_order_xyz != 0 ? rot_matrix(actor.rot) : rot_matrix_yxz(actor.rot);
    if (actor.scale != Vec3s{0x1000, 0x1000, 0x1000}) scale_matrix(m, {actor.scale.x, actor.scale.y, actor.scale.z});
    return m;
}

bool is_far(const Transform& a, const Transform& b) {
    for (std::size_t i = 0; i < 3; ++i) {
        if (std::abs(a.translation[i] - b.translation[i]) > kLongestStep) return true;
    }
    return false;
}

std::array<float, 3> to_floats(const Vec3s& v) {
    return {static_cast<float>(v.x), static_cast<float>(v.y), static_cast<float>(v.z)};
}

// `v` in the space that `rotation` turns out of.
std::array<float, 3> turn_back(const Transform& t, const Vec3s& v) {
    const std::array<float, 3> in = to_floats(v);
    std::array<float, 3> out{};
    for (std::size_t c = 0; c < 3; ++c) {
        for (std::size_t r = 0; r < 3; ++r) out[c] += t.rotation[r][c] * in[r];
    }
    return out;
}

template <typename Color>
std::array<float, 3> color_of(const Color& c) {
    return {static_cast<float>(c[0]), static_cast<float>(c[1]), static_cast<float>(c[2])};
}

// The bones with the pose of the actor's own model, whatever the model whose vertices it borrows.
std::vector<Transform> bones_of(World& world, const Actor& actor, const fmt::SkinModel& skin, const Transform& base) {
    std::vector<Transform> out(skin.bones.size());
    for (std::size_t i = 0; i < out.size(); ++i) {
        const s16 parent = skin.bones[i].parent;
        const Transform turn = to_transform(local_bone_matrix(world, actor, skin, i));
        out[i] = (parent < 0 ? base : out[static_cast<std::size_t>(parent)]) * turn;
    }
    return out;
}

// The player whose outline this body leaves on the floor: his own body, or what he rides.
const Actor* outlined_player(const World& world, const Actor& actor) {
    for (const PlayerState& player : world.players()) {
        const Actor* body = player.connected != 0 ? world.actor(player.actor) : nullptr;
        if (body == nullptr) continue;
        if (body->mount == actor.self || (!world.exists(body->mount) && body->self == actor.self)) return body;
    }
    return nullptr;
}

}  // namespace

Transform operator*(const Transform& a, const Transform& b) {
    Transform out;
    for (std::size_t r = 0; r < 3; ++r) {
        for (std::size_t c = 0; c < 3; ++c) {
            for (std::size_t i = 0; i < 3; ++i) out.rotation[r][c] += a.rotation[r][i] * b.rotation[i][c];
        }
        out.translation[r] = a.translation[r];
        for (std::size_t i = 0; i < 3; ++i) out.translation[r] += a.rotation[r][i] * b.translation[i];
    }
    return out;
}

Transform lerp(const Transform& a, const Transform& b, float t) {
    Transform out;
    for (std::size_t r = 0; r < 3; ++r) {
        for (std::size_t c = 0; c < 3; ++c) {
            out.rotation[r][c] = a.rotation[r][c] + (b.rotation[r][c] - a.rotation[r][c]) * t;
        }
        out.translation[r] = a.translation[r] + (b.translation[r] - a.translation[r]) * t;
    }
    return out;
}

const DrawnActor* ActorDrawList::find(EntityRef actor) const {
    const auto found = index_.find(actor.id);
    return found != index_.end() ? &actors_[found->second] : nullptr;
}

void ActorDrawList::capture(World& world, int slot) {
    last_ = std::move(actors_);
    last_index_ = std::move(index_);
    actors_.clear();
    index_.clear();
    carried_.clear();
    slot_ = slot;
    add_all(world, world.game().root_actors, nullptr);
    last_.clear();
    last_index_.clear();
}

void ActorDrawList::add_all(World& world, EntityRef first, const Holder* holder) {
    for (Actor* actor = world.actor(first); actor != nullptr; actor = world.actor(actor->next_sibling)) {
        if (actor->being_removed == 0) add(world, *actor, holder);
    }
}

// [8003F114, 8004FE88, 80085AE4]
void ActorDrawList::add(World& world, Actor& actor, const Holder* holder) {
    if (actor.not_drawn != 0) return;  // nor what hangs on it
    ActorSystem& system = blasto::actors(world);
    const GameState& game = world.game();

    DrawnActor d;
    d.actor = actor.self;
    d.screen_space = actor.screen_space != 0 || (holder != nullptr && holder->screen_space);
    d.held = holder != nullptr || actor.has_own_matrix != 0;
    const Matrix turn = own_rotation(actor);
    d.now = to_transform(turn);
    const Transform* carrier = nullptr;
    if (actor.screen_space != 0) {
        d.now.translation = {static_cast<float>(actor.pos.x), static_cast<float>(actor.pos.y),
                             static_cast<float>(actor.pos.z)};
    } else {
        Matrix own = turn;
        own.t = actor.pos;
        const auto bone = actor.has_own_matrix != 0 ? carried_.find(actor.self.id) : carried_.end();
        const Transform* base = bone != carried_.end() ? &bone->second : holder != nullptr ? &holder->place : nullptr;
        d.now = base != nullptr ? *base * to_transform(own) : to_transform(own);
        if (bone != carried_.end()) carrier = &bone->second;
    }
    d.anchor_now = carrier != nullptr ? *carrier : d.now;

    // --- What is drawn ---
    const ModelData data = system.data(actor);
    d.kind = DrawnActor::Kind::None;
    if (const Model* model = world.model(actor.model)) {
        d.model = model->name;
        d.level = model->level;
    }
    const OwnMesh* mesh = system.own_mesh(actor.self);
    if (mesh == nullptr && data.rigid != nullptr) mesh = system.own_mesh(actor.model);
    if (mesh != nullptr) {
        d.kind = DrawnActor::Kind::Own;
        d.mesh = mesh;
        d.skin = data.skin;
        d.rigid = data.rigid;
    } else if (data.rigid != nullptr) {
        d.kind = DrawnActor::Kind::Rigid;
        d.rigid = data.rigid;
    } else if (data.skin != nullptr) {
        d.bones_now = bones_of(world, actor, *data.skin, d.now);
        for (std::size_t i = 0; i < d.bones_now.size(); ++i) {
            const s32 number = bone_number(data.skin->bones[i]);
            if (number == actor.gun_bone && actor.gun) carried_.insert_or_assign(actor.gun.id, d.bones_now[i]);
            if (number == actor.jetpack_bone && actor.jetpack)
                carried_.insert_or_assign(actor.jetpack.id, d.bones_now[i]);
        }
        if (game.draw_models_enabled != 0) {
            d.kind = DrawnActor::Kind::Skin;
            d.skin = data.skin;
            if (const Model* other = world.model(actor.skin_model)) {
                if (const ModelData skin = system.data(*other); skin.skin != nullptr) {
                    d.skin = skin.skin;
                    d.model = other->name;
                }
            }
        }
    }

    // --- Light, colour ---
    if (d.kind == DrawnActor::Kind::Skin) {
        // Lights 1 and 2 stand in the world, or before the eye when the actor does; light 3 goes with the actor.
        const Transform own = d.screen_space ? Transform{{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}}, {}} : to_transform(turn);
        d.light_direction = {turn_back(own, game.light1_dir), turn_back(own, game.light2_dir),
                             to_floats(actor.light_dir)};
        d.light_color = {color_of(game.light1_color), color_of(game.light2_color), color_of(actor.light_color)};
        d.tint = {actor.tint_active != 0,
                  actor.vertex_tint_blend != 0,
                  static_cast<u8>(actor.vertex_tint.x),
                  static_cast<u8>(actor.vertex_tint.y),
                  static_cast<u8>(actor.vertex_tint.z),
                  actor.vertex_tint_amount};
        const bool in_water = (actor.sense_flags & kSenseWater) != 0 && actor.water_y <= kHighestWater;
        if (actor.clip_at_height != 0) {
            d.clipped = true;
            d.clip_y = static_cast<float>(actor.clip_height);
        } else if (in_water && world.player(slot_).camera_above_water != 0) {
            d.clipped = true;
            d.clip_y = static_cast<float>(actor.water_y);
        }
        d.clip_color = static_cast<u32>(actor.tint_color) & 0xFFFFFF;
        d.face_offset = {static_cast<u8>(actor.face_texture_a), static_cast<u8>(actor.face_texture_b),
                         static_cast<u8>(actor.face_texture_c), static_cast<u8>(actor.face_texture_d)};
    }
    if (actor.clip_top_y != actor.clip_bottom_y) {
        d.wipe_top = static_cast<float>(actor.clip_top_y - actor.pos.y);
        d.wipe_bottom = static_cast<float>(actor.clip_bottom_y - actor.pos.y);
    }
    d.depth_offset = actor.draw_depth_offset;

    // --- Shadow ---
    d.shadow_y = static_cast<float>(actor.floor_y);
    d.shadow = actor.shadow != 0 && actor.floor_found != 0;
    d.shadow_radius = static_cast<float>(actor.shadow_size + (actor.shadow_size >> 1));
    if (const Actor* player = game.shadows_enabled != 0 ? outlined_player(world, actor) : nullptr) {
        d.silhouette = d.kind == DrawnActor::Kind::Skin;
        d.shadow_y = static_cast<float>(player->floor_y);
    }

    // --- The tick before ---
    d.before = d.now;
    d.anchor_before = d.anchor_now;
    d.bones_before = d.bones_now;
    d.shadow_y_before = d.shadow_y;
    if (const auto found = last_index_.find(actor.self.id); found != last_index_.end()) {
        DrawnActor& old = last_[found->second];
        if (!is_far(old.now, d.now) && old.screen_space == d.screen_space) {
            d.before = old.now;
            d.anchor_before = old.anchor_now;
            if (old.skin == d.skin && old.bones_now.size() == d.bones_now.size())
                d.bones_before = std::move(old.bones_now);
            if (std::abs(old.shadow_y - d.shadow_y) < 200.f) d.shadow_y_before = old.shadow_y;
        }
    }

    const Holder self{d.now, d.screen_space};
    index_.emplace(actor.self.id, actors_.size());
    actors_.push_back(std::move(d));
    add_all(world, actor.first_child, &self);
}

}  // namespace blasto
