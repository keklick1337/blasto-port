#include "view/world/world_view.h"

#include "game/level/level_system.h"
#include "game/world.h"
#include "render/frame/renderer.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace blasto::view {

namespace {

constexpr float kLargestObject = 3000.f;  // from its middle

Vec3 to_vec(const Vec3i& v) { return {static_cast<float>(v.x), static_cast<float>(v.y), static_cast<float>(v.z)}; }
std::uint8_t byte_of(s32 v) { return static_cast<std::uint8_t>(std::clamp(v, 0, 255)); }
Color mix(Color a, Color b, float t) {
    const auto channel = [t](std::uint8_t x, std::uint8_t y) {
        return static_cast<std::uint8_t>(lerp(static_cast<float>(x), static_cast<float>(y), t) + 0.5f);
    };
    return {channel(a.r, b.r), channel(a.g, b.g), channel(a.b, b.b)};
}

sh::gfx::Mat4 matrix_of(const Transform& t) {
    sh::gfx::Mat4 m;
    for (std::size_t r = 0; r < 3; ++r) {
        for (std::size_t c = 0; c < 3; ++c) m.at(static_cast<int>(r), static_cast<int>(c)) = t.rotation[r][c];
        m.at(static_cast<int>(r), 3) = t.translation[r];
    }
    return m;
}

}  // namespace

WorldView::WorldView(const ViewServices& services)
    : services_(services), sky_(services.textures, services.renderer.textures()),
      models_(services.renderer.meshes(), services.textures), shadows_(services.renderer) {}

WorldView::~WorldView() = default;

void WorldView::reset() {
    fresh_ = true;
    before_ = now_ = {};
    actors_ = {};
    presence_.reset();
    leaving_.clear();
    // The models belong to the world that is gone; the levels are the same files in the next one.
    models_.clear();
}

std::uint64_t WorldView::polygon_key(EntityRef owner, s32 cell, s32 polygon) {
    return static_cast<std::uint64_t>(static_cast<u32>(owner.id)) << 40 ^ static_cast<std::uint64_t>(static_cast<u32>(cell)) << 16 ^
           static_cast<std::uint64_t>(static_cast<u32>(polygon) & 0xFFFF);
}

void WorldView::tick(const World& world) {
    before_ = std::move(now_);
    now_ = {};
    const std::vector<DrawnActor> last = services_.options.distance_fade
                                             ? std::vector<DrawnActor>(actors_.actors().begin(), actors_.actors().end())
                                             : std::vector<DrawnActor>{};
    // The list only reads; its interface is the one of the simulation's other parts.
    actors_.capture(const_cast<World&>(world), slot_);

    const GameState& g = world.game();
    const PlayerState& p = world.player(slot_);
    Surroundings& s = now_.around;
    s.distance.fog_start = static_cast<float>(g.draw_distance);
    s.distance.limit = static_cast<float>(g.far_distance);
    s.distance.background = {byte_of(g.background_red), byte_of(g.background_green), byte_of(g.background_blue)};
    s.sky_id = g.sky_id;
    s.sky_brightness = static_cast<float>(g.sky_brightness);
    s.sky_column_shift = g.sky_column_shift;
    const Actor* player = world.actor(p.actor);
    const Actor* camera = world.actor(p.camera);
    s.sky_visible = !player || !camera || player->water_y >= camera->pos.y;
    s.horizon.enabled = g.water_enabled != 0;
    s.horizon.y = static_cast<float>(g.level_tag12);
    s.horizon.color = {byte_of(g.water_red), byte_of(g.water_green), byte_of(g.water_blue)};
    s.horizon.translucent = g.water_semi_transparent != 0;
    s.horizon.blend_mode = g.water_blend_mode;
    s.horizon.scroll_shift = g.water_anim_shift;
    s.under_water = p.camera_under_water != 0;
    s.tinted = p.water_tint_active != 0 && p.water_tint_forced == 0;
    s.tint = {byte_of(g.water_tint_red), byte_of(g.water_tint_green), byte_of(g.water_tint_blue)};
    s.tint_blend_mode = g.water_tint_blend_mode;
    s.darkness = static_cast<float>(g.white_flash);
    s.game_time = static_cast<double>(g.game_time);

    const auto& system = world.system<LevelSystem>();
    for (const LevelInstance* next = world.level(world.first_level()); next; next = world.level(next->next)) {
        const LevelInstance& level = *next;
        const LevelData* data = system.data(level.self);
        if (!data || !data->geometry) continue;
        now_.levels.push_back({level.level_id, level.self, to_vec(level.offset), static_cast<float>(level.script_int_a),
                               level.visible != 0, data->geometry});
    }
    system.parts().each([&](EntityRef object, const PartPolygon& polygon) {
        const TaggedObject* tagged = world.tagged_object(object);
        if (!tagged) return;
        const EntityRef owner = polygon.cell < 0 ? tagged->actor : tagged->level;
        now_.polygons.insert_or_assign(polygon_key(owner, polygon.cell, polygon.polygon), polygon);
    });
    // Scripts change these meshes, or free them, before the picture is drawn.
    for (const DrawnActor& a : actors_.actors())
        if (a.kind == DrawnActor::Kind::Own && a.mesh) now_.meshes.emplace(a.actor.id, *a.mesh);
    soften(world, last);
    if (fresh_) before_ = now_;
    fresh_ = false;
    // A level that is gone frees its mesh; one that only leaves for a moment is soon back.
    std::erase_if(levels_, [this](const auto& entry) {
        const auto uses = [&](const DrawnLevel& l) { return l.id == entry.first; };
        return levels_.size() > 6 && std::ranges::none_of(now_.levels, uses) && std::ranges::none_of(leaving_, uses);
    });
}

void WorldView::soften(const World& world, std::span<const DrawnActor> last) {
    if (!services_.options.distance_fade) {
        presence_.reset();
        leaving_.clear();
        return;
    }
    const auto place = [&](EntityRef ref, Vec3 otherwise) {
        const Actor* a = world.actor(ref);
        return a ? to_vec(a->pos) : otherwise;
    };
    const Vec3 player = place(world.player(slot_).actor, player_), camera = place(world.player(slot_).camera, player);
    constexpr float kJump = 2000.f;
    constexpr s32 kFirstFrames = 30;
    const auto jumped = [](Vec3 a, Vec3 b) { return sh::gfx::dot(a - b, a - b) > kJump * kJump; };
    const bool sudden =
        fresh_ || world.game().frame < kFirstFrames || jumped(player, player_) || jumped(camera, camera_);
    player_ = player;
    camera_ = camera;
    presence_.tick(world, slot_, actors_, last, sudden);

    for (DrawnLevel& l : leaving_) l.share = {l.share.now, Presence::next(l.share.now, false)};
    for (DrawnLevel& l : now_.levels) {
        const auto same = [&](const DrawnLevel& o) { return o.self == l.self && o.visible; };
        const auto old = std::ranges::find_if(before_.levels, same);
        const auto gone = std::ranges::find_if(leaving_, same);
        if (!l.visible || sudden) continue;
        const float share = old != before_.levels.end() ? old->share.now : gone != leaving_.end() ? gone->share.before : 0.f;
        l.share = {share, Presence::next(share, true)};
        if (gone != leaving_.end()) leaving_.erase(gone);
    }
    for (const DrawnLevel& l : before_.levels) {
        if (!l.visible || std::ranges::any_of(now_.levels, [&](const auto& n) { return n.self == l.self && n.visible; }))
            continue;
        leaving_.push_back(l);
        leaving_.back().share = {l.share.now, Presence::next(l.share.now, false)};
    }
    std::erase_if(leaving_, [&](const DrawnLevel& l) { return sudden || l.share.before <= 0.f; });
}

Surroundings WorldView::surroundings(float alpha) const {
    const Surroundings &a = before_.around, &b = now_.around;
    Surroundings s = b;
    s.distance.fog_start = lerp(a.distance.fog_start, b.distance.fog_start, alpha);
    s.distance.background = mix(a.distance.background, b.distance.background, alpha);
    s.sky_brightness = lerp(a.sky_brightness, b.sky_brightness, alpha);
    s.horizon.y = lerp(a.horizon.y, b.horizon.y, alpha);
    s.horizon.color = mix(a.horizon.color, b.horizon.color, alpha);
    s.darkness = lerp(a.darkness, b.darkness, alpha);
    s.game_time = a.game_time + (b.game_time - a.game_time) * static_cast<double>(alpha);
    return s;
}

std::array<float, 3> texture_between(const std::array<float, 3>& before, const std::array<float, 3>& now, float size,
                                     float alpha) {
    // A texture that scrolls goes around, and its corners go the same way together. The conveyors do 1/64 of a texture
    // in a tick; the scripts that show the pictures of one texture in turn jump by an eighth at least.
    constexpr float kPicture = 0.1f;
    std::array<float, 3> out = now;
    if (size <= 0.f) return out;
    for (std::size_t i = 0; i < 3; ++i) {
        float step = now[i] - before[i];
        step -= std::round(step / size) * size;
        if (std::abs(step) >= size * kPicture) return now;
        out[i] = now[i] - step * (1.f - alpha);
    }
    return out;
}

bool WorldView::polygon_state(std::uint64_t key, float alpha, DynamicPolygon& out, const Texture& texture) const {
    const auto now = now_.polygons.find(key);
    if (now == now_.polygons.end()) return false;
    const PartPolygon& b = now->second;
    const auto old = before_.polygons.find(key);
    const PartPolygon& a = old == before_.polygons.end() ? b : old->second;
    out.visible = b.type != 20;
    for (std::size_t i = 0; i < 3; ++i) {
        const auto corner = [i](const PartPolygon& p) {
            return Vec3{static_cast<float>(p.vertices[i].x), static_cast<float>(p.vertices[i].y), static_cast<float>(p.vertices[i].z)};
        };
        out.corners[i] = lerp(corner(a), corner(b), alpha);
        out.colors[i] = mix({a.colors[i][0], a.colors[i][1], a.colors[i][2]}, {b.colors[i][0], b.colors[i][1], b.colors[i][2]}, alpha);
    }
    for (std::size_t axis = 0; axis < 2; ++axis) {
        const auto along = [axis](const PartPolygon& p) {
            return std::array<float, 3>{static_cast<float>(p.uv[0][axis]), static_cast<float>(p.uv[1][axis]),
                                        static_cast<float>(p.uv[2][axis])};
        };
        const auto between = texture_between(along(a), along(b), static_cast<float>(axis == 0 ? texture.width : texture.height), alpha);
        for (std::size_t i = 0; i < 3; ++i) out.uv[i][axis] = between[i];
    }
    return true;
}

WorldView::LoadedLevel& WorldView::load(const DrawnLevel& level) {
    LoadedLevel& loaded = levels_[level.id];
    if (loaded.geometry != level.geometry || !loaded.mesh) {
        loaded.mesh.reset();
        loaded.geometry = level.geometry;
        loaded.mesh = std::make_unique<LevelMesh>(services_.renderer.meshes(), services_.textures, level.geometry->file,
                                                  level.geometry->name);
    }
    return loaded;
}

void WorldView::draw(const World& /*world*/, Scene& scene) {
    const float alpha = scene.alpha();
    Surroundings around = surroundings(alpha);
    around.distance = around.distance.scaled(services_.options.draw_distance);
    around.distance.fade = services_.options.distance_fade;
    // Some levels can be seen from farther above; the fade is one for all.
    for (const DrawnLevel& level : now_.levels)
        if (around.distance.fade && level.visible) around.distance.height = std::max(around.distance.height, level.height);
    sky_.draw(scene, around);
    shadows_.begin();
    for (const DrawnLevel& level : now_.levels) {
        LoadedLevel& loaded = load(level);
        if (!level.visible) continue;
        shadows_.add_level(*loaded.mesh, level.offset);
        DrawDistance distance = around.distance;
        if (level.height > 0.f && !distance.fade) distance.height = level.height;
        const auto state = [&](int x, int z, const fmt::StaticPolygon& p, DynamicPolygon& d) {
            return polygon_state(polygon_key(level.self, x | z << 16, static_cast<s32>(p.index)), alpha, d,
                                 loaded.mesh->texture(p.texture));
        };
        loaded.mesh->draw(scene, level.offset, distance, state, level.share.at(alpha));
    }
    for (const DrawnLevel& level : leaving_)
        load(level).mesh->draw(scene, level.offset, around.distance, {}, level.share.at(alpha));
    for (const DrawnActor& actor : actors_.actors()) {
        const float share = presence_.of(actor.actor).at(alpha);
        if (const std::optional<Transform> full = presence_.full_size(actor.actor)) {
            DrawnActor grown = actor;
            grown.before.rotation = grown.now.rotation = full->rotation;
            draw_actor(scene, grown, alpha, share);
        } else {
            draw_actor(scene, actor, alpha, share);
        }
    }
    if (!around.distance.fade) return;  // switched off since the last tick
    const Vec3 eye = scene.camera().pos;
    for (const Presence::Extra& e : presence_.extras()) {
        const float x = e.body.now.translation[0] - eye.x, z = e.body.now.translation[2] - eye.z;
        const float limit = around.distance.limit + kLargestObject;
        if (!e.stand_in || x * x + z * z < limit * limit)
            draw_actor(scene, e.body, alpha, e.share.at(alpha), e.stand_in);
    }
}

void WorldView::draw_actor(Scene& scene, const DrawnActor& actor, float alpha, float opacity, bool far_fade) {
    if (opacity <= 0.f) return;
    if (actor.kind == DrawnActor::Kind::Skin) return draw_skin(scene, actor, alpha, opacity);
    draw_rigid(scene, actor, alpha, opacity, far_fade);
}

void WorldView::draw_skin(Scene& scene, const DrawnActor& a, float alpha, float opacity) {
    if (!a.skin || a.bones_now.size() < a.skin->bones.size()) return;
    std::vector<Transform> bones(a.bones_now.size());
    for (std::size_t i = 0; i < bones.size(); ++i)
        bones[i] = i < a.bones_before.size() ? blasto::lerp(a.bones_before[i], a.bones_now[i], alpha) : a.bones_now[i];
    positions_.resize(a.skin->vertices.size());
    for (std::size_t i = 0; i < positions_.size(); ++i) {
        const fmt::SkinVertex& v = a.skin->vertices[i];
        const Transform& t = bones[v.bone];
        const auto x = static_cast<float>(v.position.x), y = static_cast<float>(v.position.y), z = static_cast<float>(v.position.z);
        const auto row = [&](std::size_t r) {
            return t.rotation[r][0] * x + t.rotation[r][1] * y + t.rotation[r][2] * z + t.translation[r];
        };
        positions_[i] = {row(0), row(1), row(2)};
        if (a.screen_space) positions_[i] = scene.from_eye(scene.with_console_limit(positions_[i]));
    }
    const Transform place = blasto::lerp(a.before, a.now, alpha);
    SkinDraw d;
    d.model = a.skin;
    d.pictures = a.model.view();
    d.positions = positions_;
    d.light.direction = a.light_direction;
    d.light.color = a.light_color;
    // [8004FE88] The original turns the normals by the actor and then twice by the camera; it is the look of the shine.
    sh::gfx::Mat4 eye = scene.world_to_eye(), turn = matrix_of(place);
    for (int r = 0; r < 3; ++r) eye.at(r, 3) = turn.at(r, 3) = 0.f;
    for (int c = 0; c < 3; ++c) {
        const float length = std::sqrt(turn.at(0, c) * turn.at(0, c) + turn.at(1, c) * turn.at(1, c) + turn.at(2, c) * turn.at(2, c));
        for (int r = 0; r < 3 && length > 0.f; ++r) turn.at(r, c) /= length;
    }
    const sh::gfx::Mat4 mirror = turn * eye * eye;
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c) d.mirror[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)] = mirror.at(r, c);
    d.tinted = a.tint.active;
    d.tint_translucent = a.tint.translucent;
    d.tint = {a.tint.r, a.tint.g, a.tint.b};
    d.tint_amount = static_cast<float>(a.tint.amount) / 256.f;
    d.clipped = a.clipped;
    d.clip_at = {place.translation[0], a.clip_y, place.translation[2]};
    d.clip_color = color_from_word(a.clip_color);
    d.face_offset = a.face_offset;
    d.in_front = a.screen_space;
    d.bias = kBodiesBeforeWorld - static_cast<float>(a.depth_offset);
    d.opacity = opacity;
    models_.draw_skin(scene, d);

    const Vec3 at{place.translation[0], place.translation[1], place.translation[2]};
    const float floor = lerp(a.shadow_y_before, a.shadow_y, alpha);
    const auto shade = static_cast<std::uint8_t>(0x3C * opacity);
    if (a.silhouette) {
        shadows_.draw_outline(scene, ModelDrawer::corners_of(d), at, floor);
    } else if (a.shadow) {
        shadows_.draw_patch(scene, {.center = {at.x, floor, at.z}, .half_width = a.shadow_radius, .half_depth = a.shadow_radius},
                            services_.textures.find("SHADOW"), {shade, shade, shade}, Blend::Subtract);
    }
}

void WorldView::draw_rigid(Scene& scene, const DrawnActor& a, float alpha, float opacity, bool far_fade) {
    RigidDraw d;
    d.opacity = opacity;
    d.far_fade = far_fade;
    d.clear_glass = services_.options.clear_glass;
    d.place = matrix_of(blasto::lerp(a.before, a.now, alpha));
    d.screen_space = a.screen_space;
    d.sway = !a.held;  // the original's do, and leave the hand, which does not
    d.bias = static_cast<float>(a.depth_offset) * -4.f;
    d.wipe_from = a.wipe_top;
    d.wipe_to = a.wipe_bottom;
    const LevelMesh* level = nullptr;
    for (const std::vector<DrawnLevel>* list : {&leaving_, &now_.levels})
        for (const DrawnLevel& l : *list)
            if (a.level && l.self == a.level) level = levels_[l.id].mesh.get();
    const std::string_view name = a.model.view();
    const TextureOf texture = [&](int index) {
        if (level) return level->texture(index);
        const bool named = a.rigid && index >= 0 && static_cast<std::size_t>(index) < a.rigid->textures.size();
        return models_.model_texture(name, index,
                                     named ? a.rigid->textures[static_cast<std::size_t>(index)].name : std::string_view{});
    };
    if (a.kind == DrawnActor::Kind::Own) {
        const auto mesh = now_.meshes.find(a.actor.id);
        if (mesh == now_.meshes.end()) return;
        std::vector<DynamicPolygon> polygons;
        std::vector<Texture> textures;
        polygons.reserve(mesh->second.triangles.size());
        textures.reserve(mesh->second.triangles.size());
        for (const OwnMesh::Triangle& t : mesh->second.triangles) {
            DynamicPolygon p;
            for (std::size_t i = 0; i < 3; ++i) {
                p.corners[i] = {static_cast<float>(t.corners[i].x), static_cast<float>(t.corners[i].y), static_cast<float>(t.corners[i].z)};
                p.colors[i] = color_from_word(t.colors[i]);
                p.uv[i] = {static_cast<float>(t.uv[i * 2]), static_cast<float>(t.uv[i * 2 + 1])};
            }
            p.translucent = t.translucent != 0;
            polygons.push_back(p);
            textures.push_back(texture(t.texture));
        }
        models_.draw_polygons(scene, polygons, textures, d);
    } else if (a.rigid) {
        d.state = [&](const fmt::StaticPolygon& p, DynamicPolygon& out) {
            return polygon_state(polygon_key(a.actor, -1, static_cast<s32>(p.index)), alpha, out, texture(p.texture));
        };
        models_.draw_rigid(scene, *a.rigid, texture, d);
    }
}

}  // namespace blasto::view
