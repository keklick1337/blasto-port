#include "game/actors/anim.h"

#include "game/actors/actors.h"
#include "game/math/fixed.h"

#include <algorithm>
#include <string>

namespace blasto {
namespace {

// The animation of a player's body while he carries or rides somebody, by the animation asked for.  // [D_800C3BF0]
constexpr std::array<u8, 64> kMountedAnims = {0x11, 0x12, 0x11, 0, 2,    0x11, 0x1B, 0x1A, 0x11, 1,    0x1C, 1, 0x17,
                                              0x18, 0xA,  0x16, 3, 0xB,  0xC,  0xD,  0xE,  0xF,  0x10, 8,    9, 0x11,
                                              6,    7,    4,    5, 0x11, 0x15, 0x19, 0x11, 0x11, 0x11, 0x11};

constexpr s32 whole(s32 frame) { return frame & ~0xFF; }

s32 own_anim(World& world, const Actor& actor, s32 anim) {
    if (!actor.mount || world.player_slot_of(actor.self) < 0) return anim;
    return anim >= 0 && anim < static_cast<s32>(kMountedAnims.size()) ? kMountedAnims[static_cast<std::size_t>(anim)]
                                                                      : 0;
}

// The common part of anim_set, anim_set_now and anim_set_at: `first` is the frame to start from. False: there is no
// such animation.
bool begin(Actor& actor, s32 anim, s32 first) {
    if (wrap_mul(first, 0x100) < 0) {
        actor.anim_status = static_cast<s32>(AnimStatus::Finished);
        return false;
    }
    actor.anim_status = static_cast<s32>(AnimStatus::Set);
    actor.anim_running = 0;
    actor.anim_id = anim;
    return true;
}

s32 start(World& world, Actor& actor, s32 anim, s32 offset, bool blend) {
    if (actor.anim_id != anim) {
        const s32 first = anim_first_frame(world, actor, own_anim(world, actor, anim)) + offset;
        if (begin(actor, anim, first)) {
            if (blend) {
                actor.anim_next_frame = first * 0x100;
                actor.anim_frame = whole(actor.anim_frame);
            } else {
                actor.anim_frame = first * 0x100;
            }
            anim_apply_root_motion(world, actor, false);
        }
    }
    if (Actor* mount = world.actor(actor.mount)) return start(world, *mount, anim, offset, blend);
    return actor.anim_id;
}

s32 upper_start(World& world, Actor& actor, s32 anim, bool blend) {
    if (actor.upper_anim_id == anim) return anim;
    const CharacterDef* character = actors(world).character(actor.upper_character_id);
    const s32 first = character != nullptr ? character->first_frame(anim) : CharacterDef::kNoFrame;
    if (first < 0) {
        actor.upper_anim_status = static_cast<s32>(AnimStatus::Finished);
        return actor.upper_anim_id;
    }
    actor.upper_anim_status = static_cast<s32>(AnimStatus::Set);
    actor.upper_anim_id = anim;
    if (blend) {
        actor.upper_anim_next_frame = first * 0x100;
        actor.upper_anim_frame = whole(actor.upper_anim_frame);
    } else {
        actor.upper_anim_frame = first * 0x100;
    }
    return anim;
}

// Puts a frame back into first..last and the next one behind it; true when that took a jump.  // [8007AF68, 8007B000]
bool wrap_frames(s32& frame, s32& next, s32 first, s32 last, bool once) {
    const s32 end = (last + 1) * 0x100;
    const s32 length = (last - first + 1) * 0x100;
    bool jumped = false;
    if (frame >= end) {
        frame -= length;
        jumped = true;
    }
    if (frame < first * 0x100) {
        frame += length;
        jumped = true;
    }
    next = frame + 0x100;
    if (!once && next >= end) {
        next -= length;
        jumped = true;
    }
    return jumped;
}

// One tick of a track. Only Playing moves the body by its root bone.
AnimStatus advance(s32& frame, s32& next, s32 first, s32 last, s32 speed, s32 blend_speed, bool once) {
    if (frame < first * 0x100 || frame > last * 0x100) {
        next = first * 0x100;
        if ((frame + blend_speed) >> 8 == frame >> 8) {
            frame += blend_speed;
            return AnimStatus::Blending;
        }
        frame = next = (speed >= 0 ? first : last) * 0x100;
        return AnimStatus::Started;
    }
    frame = first == last ? last * 0x100 : frame + speed;
    if (!wrap_frames(frame, next, first, last - 1, once)) return AnimStatus::Playing;
    if (once) {
        frame = next = last * 0x100;
    } else {
        frame += 0x100 - speed;
    }
    return AnimStatus::Finished;
}

void play(World& world, Actor& actor, s32 anim, s32 speed, s32 blend_speed, bool once) {
    const s32 own = own_anim(world, actor, anim);
    anim_step(world, actor, anim_first_frame(world, actor, own), anim_last_frame(world, actor, own), speed, blend_speed,
              once);
    if (Actor* mount = world.actor(actor.mount)) play(world, *mount, anim, speed, blend_speed, once);
}

s32 upper_play(World& world, Actor& actor, s32 anim, s32 speed, s32 blend_speed, bool once) {
    const CharacterDef* character = actors(world).character(actor.upper_character_id);
    const s32 first = character != nullptr ? character->first_frame(anim) : CharacterDef::kNoFrame;
    const s32 last = character != nullptr ? character->last_frame(anim) : CharacterDef::kNoFrame;
    actor.upper_anim_status = static_cast<s32>(
        advance(actor.upper_anim_frame, actor.upper_anim_next_frame, first, last, speed, blend_speed, once));
    return actor.upper_anim_status;
}

// A set of animations of the player: where its frames go.
struct SetInfo {
    std::string_view file;  // for set 4: with the number of the variant behind it
    std::size_t area = 0;   // in PlayerAnimSets::areas
    s32 frames = 0;         // of one variant
};
constexpr std::array<FrameSpan, 4> kAreas = {{{0x1CF, 0x12C}, {0x2FB, 0x28}, {0x325, 0x32}, {0x357, 0x32}}};

constexpr SetInfo set_info(s32 set) {
    switch (set) {
        case 1:
            return {"BLASTKF", 0, 0x12C};
        case 2:
            return {"BLASTJP", 0, 0x12C};
        case 3:
            return {"BLASTSW", 0, 0x12C};
        case 4:
            return {"BLASTS", 0, 0x12C};
        case 10:
            return {"BLASTE", 1, 0x28};
        case 11:
            return {"BLASTID", 2, 0x32};
        case 13:
            return {"BLASTED", 3, 0x32};
        default:
            return {};
    }
}
constexpr s32 kBaseSets = 5;                                // sets below share one area: one of them at a time
constexpr s32 kNeverLoaded = static_cast<s32>(0xFFFF0001);  // variant of a set whose file is missing
// The original reads the frames from the disc meanwhile, a tick or more; its scripts and the player's code wait for it.
constexpr s32 kTicksToLoad = 1;

std::string set_file(s32 set, s32 variant) {
    std::string name(set_info(set).file);
    return set == 4 ? name + std::to_string(variant) : name;
}

constexpr s32 set_key(s32 set, s32 variant) {
    return static_cast<s32>(static_cast<u32>(set) | static_cast<u32>(variant) << 16);
}

AnimBank* bank_of(World& world, int slot, s32 set) {
    if (slot < 0 || slot >= kMaxPlayers || set < 0 || set >= kAnimBanks) return nullptr;
    return &actors(world).anim_sets(slot).banks[static_cast<std::size_t>(set)];
}

}  // namespace

const std::array<FrameSpan, 4>& anim_set_areas() { return kAreas; }

s32 anim_first_frame(World& world, const Actor& actor, s32 anim) {
    const CharacterDef* character = actors(world).character(actor);
    return character != nullptr ? character->first_frame(anim) : CharacterDef::kNoFrame;
}

s32 anim_last_frame(World& world, const Actor& actor, s32 anim) {
    const CharacterDef* character = actors(world).character(actor);
    return character != nullptr ? character->last_frame(anim) : CharacterDef::kNoFrame;
}

s32 anim_speed(World& world, const Actor& actor) {
    const CharacterDef* character = actors(world).character(actor);
    return character != nullptr ? character->anim_speed : 0;
}

s32 anim_blend_speed(World& world, const Actor& actor) {
    const CharacterDef* character = actors(world).character(actor);
    return character != nullptr ? character->blend_speed : 0;
}

s32 anim_set(World& world, Actor& actor, s32 anim) { return start(world, actor, anim, 0, true); }
s32 anim_set_now(World& world, Actor& actor, s32 anim) { return start(world, actor, anim, 0, false); }
s32 anim_set_at(World& world, Actor& actor, s32 anim, s32 offset) { return start(world, actor, anim, offset, false); }

s32 anim_restart(World& world, Actor& actor, s32 anim) {
    actor.anim_id = -1;
    return anim_set(world, actor, anim);
}

s32 anim_restart_now(World& world, Actor& actor, s32 anim) {
    actor.anim_id = -1;
    return anim_set_now(world, actor, anim);
}

void anim_loop(World& world, Actor& actor, s32 anim, s32 speed, s32 blend_speed) {
    play(world, actor, anim, speed, blend_speed, false);
}

void anim_once(World& world, Actor& actor, s32 anim, s32 speed, s32 blend_speed) {
    play(world, actor, anim, speed, blend_speed, true);
}

s32 anim_step(World& world, Actor& actor, s32 first, s32 last, s32 speed, s32 blend_speed, bool once) {
    const AnimStatus status = advance(actor.anim_frame, actor.anim_next_frame, first, last, speed, blend_speed, once);
    anim_apply_root_motion(world, actor, status == AnimStatus::Playing && actor.anim_running != 0);
    actor.anim_running = 1;
    actor.anim_status = static_cast<s32>(status);
    return actor.anim_status;
}

s32 upper_anim_set(World& world, Actor& actor, s32 anim) { return upper_start(world, actor, anim, true); }
s32 upper_anim_set_now(World& world, Actor& actor, s32 anim) { return upper_start(world, actor, anim, false); }

s32 upper_anim_restart(World& world, Actor& actor, s32 anim) {
    actor.upper_anim_id = -1;
    return upper_anim_set(world, actor, anim);
}

s32 upper_anim_restart_now(World& world, Actor& actor, s32 anim) {
    actor.upper_anim_id = -1;
    return upper_anim_set_now(world, actor, anim);
}

s32 upper_anim_loop(World& world, Actor& actor, s32 anim, s32 speed, s32 blend_speed) {
    return upper_play(world, actor, anim, speed, blend_speed, false);
}

s32 upper_anim_once(World& world, Actor& actor, s32 anim, s32 speed, s32 blend_speed) {
    return upper_play(world, actor, anim, speed, blend_speed, true);
}

void anim_apply_root_motion(World& world, Actor& actor, bool move) {
    ActorSystem& system = actors(world);
    const fmt::SkinModel* skin = system.data(actor).skin;
    if (skin == nullptr) return;
    fmt::BoneKey key;
    if (actor.root_bone >= 0 && actor.root_bone < static_cast<s32>(skin->bones.size())) {
        const auto bone = static_cast<std::size_t>(actor.root_bone);
        key =
            fmt::interpolate(system.frame_key(actor, *skin, actor.anim_frame >> 8, bone),
                             system.frame_key(actor, *skin, actor.anim_next_frame >> 8, bone), actor.anim_frame & 0xFF);
    }
    const s16 yaw = static_cast<s16>(key.ry);
    const Vec3s heading{static_cast<s16>((actor.rot.x - actor.prev_root_pitch) & 0xFFF),
                        static_cast<s16>((actor.rot.y - actor.prev_root_yaw) & 0xFFF), 0};
    if (move) actor.rot.y = static_cast<s16>((actor.rot.y + yaw - actor.prev_root_yaw) & 0xFFF);
    actor.prev_root_yaw = yaw;

    const Vec3i pos{key.tx, key.ty, key.tz};
    actor.root_motion = {};
    if (move && actor.root_bone >= 0) {
        const Vec3s step{static_cast<s16>(pos.x - actor.prev_root_pos.x),
                         static_cast<s16>(pos.y - actor.prev_root_pos.y),
                         static_cast<s16>(pos.z - actor.prev_root_pos.z)};
        const Vec3i moved = apply_rotation(rot_matrix_yxz(heading), step);
        actor.root_motion = {moved.x, actor.vertical_root_motion != 0 ? moved.y : 0, moved.z};
        actor.vel.x += actor.root_motion.x;
        actor.vel.y += actor.root_motion.y;
        actor.vel.z += actor.root_motion.z;
    }
    actor.prev_root_pos = pos;
}

bool anim_passed_frame(s32 before, s32 now, s32 frame) {
    if (now < before) before = 0;
    return now >= frame && before < frame;
}

void anim_sets_reset(World& world, int slot) {
    ActorSystem& system = actors(world);
    PlayerAnimSets& sets = system.anim_sets(slot);
    sets = {};
    sets.banks[0].character = system.find_character("BLASTO");
    for (const s32 set : {10, 13, 11, 2, 1, 3, 4}) {
        sets.banks[static_cast<std::size_t>(set)].character = system.find_character(set_file(set, 0));
    }
    Actor* player = world.actor(world.player(slot).actor);
    if (player == nullptr) return;
    player->requested_anim_set = -1;
    player->upper_character_id = sets.banks[0].character;
    player->anim_set_slot = 0;
    player->upper_anim_set = 0;
    anim_set_request(world, slot, 3, 0);
}

void anim_set_request(World& world, int slot, s32 set, s32 variant) {
    AnimBank* bank = bank_of(world, slot, set);
    Actor* player = bank != nullptr ? world.actor(world.player(slot).actor) : nullptr;
    if (player == nullptr || set_info(set).frames == 0) return;
    if (set == 4) bank->character = actors(world).find_character(set_file(set, variant));
    if (set == 3) variant = 0;
    if (set == 1 || set == 2) {
        if (world.player(slot).movement_mode == static_cast<s32>(MovementMode::UnderWater)) return;
        variant = 0;
    }
    if (bank->locked != 0 || player->requested_anim_set == set_key(set, variant)) return;
    if (set < kBaseSets) {
        for (s32 other = 0; other < kBaseSets; ++other) {
            if (other != set)
                *bank_of(world, slot, other) = {bank_of(world, slot, other)->character, -1,
                                                bank_of(world, slot, other)->locked, 0};
        }
    }
    player->requested_anim_set = set_key(set, variant);
    if (bank->variant == variant) return;
    if (actors(world).files().skin(Name8(set_file(set, variant))) == nullptr) {
        bank->variant = kNeverLoaded;
        return;
    }
    bank->variant = ~variant;
    bank->ticks_to_load = kTicksToLoad;
}

// The end of the disc access.  // [80079EFC]
void ActorSystem::advance_loading() {
    for (PlayerAnimSets& sets : anim_sets_) {
        for (s32 set = 0; set < kAnimBanks; ++set) {
            AnimBank& bank = sets.banks[static_cast<std::size_t>(set)];
            if (bank.ticks_to_load == 0 || --bank.ticks_to_load != 0) continue;
            const s32 variant = ~bank.variant;
            const SetInfo info = set_info(set);
            bank.variant = variant;
            sets.areas[info.area] = {Name8(set_file(set, variant)), set == 4 ? 0 : variant * info.frames};
        }
    }
}

s32 anim_set_use(World& world, Actor& actor, s32 set, s32 variant) {
    const int slot = std::max(world.player_slot_of(actor.self), 0);
    if (set == 0) {
        actor.active_anim_set = 0;
        actor.anim_set_is_scripted = 0;
        actor.forward_speed = 0;
        actor.character_id = bank_of(world, slot, 0)->character;
        return 1;
    }
    AnimBank* bank = bank_of(world, slot, set);
    if (bank == nullptr) return -1;
    if (actor.requested_anim_set != set_key(set, variant)) return bank->locked != 0 ? -2 : -1;
    if (bank->variant < 0) return 0;
    bank->variant = variant;
    actor.anim_set_is_scripted = set >= kBaseSets ? 1 : 0;
    actor.forward_speed = 0;
    actor.character_id = bank->character;
    actor.active_anim_set = actor.requested_anim_set;
    return variant >= 0 ? 1 : 0;
}

s32 anim_set_lock(World& world, int slot, s32 set, bool locked) {
    AnimBank* bank = bank_of(world, slot, set);
    if (bank == nullptr) return 0;
    const s32 old = bank->locked;
    bank->locked = locked ? 1 : 0;
    return old;
}

bool anim_set_is_loaded(World& world, int slot) {
    for (s32 set = 0; set < kBaseSets; ++set) {
        if (bank_of(world, slot, set)->variant != -1) return true;
    }
    return false;
}

}  // namespace blasto
