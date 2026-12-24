#include "game/actors/skeleton.h"
#include "game/effects/effects.h"

#include <algorithm>

namespace blasto {

namespace {

constexpr s32 kShadowWanted = 0x29A;  // Actor::shadow before the billboard is made

s16 to_short(s32 value) { return static_cast<s16>(value); }

}  // namespace

void Effects::water_ripples(const Actor& actor, s32 count) {
    const Vec3i surface{actor.pos.x, actor.water_y, actor.pos.z};
    set_emitter_color(create_emitter(EmitterType::SurfaceBubbles, {surface.x, surface.y + 100, surface.z}, count), 0x37,
                      0x37, 0x37);
    set_emitter_color(create_emitter(EmitterType::SurfaceSmoke, surface, 4), 0x1E, 0x1E, 0x1E);
    set_emitter_color(create_emitter(EmitterType::SurfaceSmoke, surface, 4), 0x19, 0x19, 0x32);
}

void Effects::body_effects(Actor& actor, s32 kind) {
    const bool now = (world_.game().frame & 7) == 0;
    switch (kind) {
        case 8:
            if (now) water_ripples(actor, 0x10);
            break;
        case 2:  // in lava or fire
        case 7:
            if (now) {
                Vec3i pos = actor.pos;
                pos.x += (world_.random().next() % 6 - 3) * 70;
                pos.z += (world_.random().next() % 6 - 3) * 70;
                create_emitter(EmitterType::PlasmaSteam, pos, 8);
                create_emitter(EmitterType::SmallSmokePuff, pos, 8);
            }
            break;
        case 6:
            set_emitter_color(create_emitter(EmitterType::RedSmoke, {actor.pos.x, actor.pos.y - 350, actor.pos.z}, 64),
                              0x96, 0, 0);
            set_emitter_color(create_emitter(EmitterType::RedSmoke, actor.pos, 64), 0x96, 0, 0);
            break;
        default:
            break;
    }
}

// --- Shadows ---------------------------------------------------------------------------------------------------------

s32 Effects::attach_shadow(Actor& actor) {
    if (actor.shadow != 0 && actor.shadow != kShadowWanted) return 0;
    const s32 made = create_billboard(BillboardType::Shadow, actor.pos);
    actor.shadow = made != 0 ? made : kShadowWanted;
    if (made != 0) set_billboard_color(made, 0x3C, 0x3C, 0x3C);
    actor.floor_found = 1;
    actor.floor_y = actor.pos.y;
    return actor.shadow;
}

void Effects::update_shadow(Actor& actor) {
    if (actor.shadow == 0) return;
    if (actor.shadow == kShadowWanted) {
        const s32 made = create_billboard(BillboardType::Shadow, actor.pos);
        if (made == 0) return;
        actor.shadow = made;
        set_billboard_color(made, 0x3C, 0x3C, 0x3C);
        return;
    }
    const bool visible = actor.floor_found != 0 && actor.hidden == 0;
    set_billboard_hidden(actor.shadow, !visible);
    if (!visible) return;
    const s32 r = actor.shadow_size + (actor.shadow_size >> 1);
    for (u32 corner = 0; corner < 4; ++corner) {
        set_billboard_corner(
            actor.shadow, corner,
            {actor.pos.x + (corner < 2 ? r : -r), actor.floor_y, actor.pos.z + ((corner & 1) == 0 ? r : -r)});
    }
    set_billboard_depth_bias(actor.shadow, r >> 3);
}

// The original does this while it draws the actors.  // [part of 8003F114]
void Effects::update_shadow_tree(EntityRef first) {
    for (Actor* actor = world_.actor(first); actor != nullptr; actor = world_.actor(actor->next_sibling)) {
        if (actor->being_removed == 0) update_shadow(*actor);
        update_shadow_tree(actor->first_child);
    }
}

void Effects::update_shadows() { update_shadow_tree(world_.game().root_actors); }

// --- Flames ----------------------------------------------------------------------------------------------------------

void Effects::burst_of_flame(const Matrix& place, const Vec3s& offset, s32 size) {
    set_billboard_size(create_billboard(BillboardType::JetPuff, transform(place, offset)), size + 7);
}

void Effects::draw_jetpack_flames(Actor& jetpack) {
    const int slot = slot_of(jetpack);
    show_fuel(slot, jetpack.script_short_b);
    if (jetpack.hidden != 0 || jetpack.not_drawn != 0) return;
    const s32 left = jetpack.script_short_a << 2;
    const s32 right = jetpack.script_short_c << 2;
    pictures_.flames.push_back({jetpack.self, {-0x28, 0x14, -0x96}, left});
    pictures_.flames.push_back({jetpack.self, {0x23, 0x14, -0x96}, right});
    if (jetpack.on_screen == 0 || (left | right) == 0 || (world_.game().frame & 3) != 0) return;
    const Actor* wearer = world_.actor(world_.player(slot).actor);
    Matrix place;
    if (wearer == nullptr || !actor_bone_matrix(world_, *wearer, 0, place)) return;
    burst_of_flame(place, {to_short(-0x28 - left), -0x1C2, -0x9B}, left);
    burst_of_flame(place, {to_short(right + 0x23), -0x1C2, -0x9B}, right);
}

void Effects::draw_jet_flame(Actor& actor, s32 size, const Vec3s& offset) {
    const s32 length = size << 2;
    pictures_.flames.push_back({actor.self, offset, length});
    if (length == 0 || (world_.game().frame & 3) != 0) return;
    Matrix place;
    if (!actor_bone_matrix(world_, actor, 0, place)) return;
    burst_of_flame(place, {offset.x, to_short(offset.y + (size * 16 + length) * 2), offset.z}, length);
}

// --- Columns and ribbons ---------------------------------------------------------------------------------------------

s32 Effects::draw_steam_jet(Actor& actor, bool whole) {
    constexpr s32 kPiece = 800;
    const s32 cut = whole ? 0 : actor.script_int_d - actor.script_int_c;
    SteamJet jet;
    jet.actor = actor.self;
    jet.pos = actor.pos;
    jet.top = actor.pos.y + (actor.height >> 1);
    jet.end = actor.vector_a.y - cut * kPiece;
    jet.frame = world_.game().frame + cut;
    pictures_.steam_jets.push_back(jet);
    const s32 length = jet.end - jet.top;
    return cut + (length > 0 ? (length + kPiece - 1) / kPiece : 0);
}

void Effects::draw_ribbon_to_player(const Actor& from) {
    const s32 time = world_.game().frame;
    if (ribbon_time_ != time - 1) ribbon_length_ = 0;
    if (ribbon_length_ < 25) ++ribbon_length_;
    ribbon_time_ = time;
    pictures_.ribbons.push_back(
        {from.self, world_.player(world_.nearest_player(from.pos)).actor, ribbon_length_, time});
}

}  // namespace blasto
