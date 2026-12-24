#pragma once

#include "game/state_io.h"
#include "game/world.h"

#include <array>
#include <vector>

namespace blasto {

// Frames first..last of a model, counted from 0.
struct AnimRange {
    s32 anim = 0;
    s32 first = 0;
    s32 last = 0;
    void sync(StateIo& io) { io.sync(anim), io.sync(first), io.sync(last); }
};

// Played when an animation arrives at a frame. sound >= 0x100: a step (0x100 left, 0x200 right; the floor under the
// actor gives the low digit), otherwise a sound of the bank of the enemies.
struct AnimSound {
    static constexpr s16 kOfShots = -1;  // as a frame, first in the list: the sound of the character's shots instead

    s16 frame = 0;
    s16 sound = 0;
    void sync(StateIo& io) { io.sync(frame), io.sync(sound); }
};

// A place on the body where one shot kills, by the level of the pistol.
struct BodyPart {
    s16 height = 0;  // 0 = none
    s16 parameter = 0;
    s16 bone = 0;
    s16 color = 0;
    void sync(StateIo& io) { io.sync(height), io.sync(parameter), io.sync(bone), io.sync(color); }
};

struct CharacterWeapon {
    Vec3i muzzle{};
    s32 kind = 0;  // number of the shot, 0 = none
    void sync(StateIo& io) { io.sync(muzzle), io.sync(kind); }
};

// What a kind of character is like: the table D_800C1CB0, filled by the script CHARDEF when the game starts. It is
// state: scripts change the speeds of a kind while they run.
struct CharacterDef {
    static constexpr s32 kNoFrame = -2;

    Name8 name{};
    std::array<CharacterWeapon, 2> weapons{};  // 08
    std::array<s16, 8> attack_frames{};        // 28 frames where a shot leaves; 1000 more = with the second weapon
    Vec3s size{200, 200, 200};                 // 38 width, height, depth of the collision box
    Vec3s drag{512, 4096, 512};                // 40
    s16 anim_speed = 0x100;                    // 48 0x100 = one frame per tick
    s16 blend_speed = 0x55;                    // 4A how fast a new animation is blended in
    s16 health = 0;                            // 4C
    s16 touch_damage = 0;                      // 4E
    s16 shot_damage = 0;                       // 50
    s16 active_range = 7000;                   // 52 farther away the actor is removed
    s16 view_range = 15000;                    // 54
    s16 touch_range = 3000;                    // 56
    u8 shot_spread = 0;                        // 58 0 = the default, 100
    u8 gravity = 12;                           // 59
    s16 view_angle = 455;                      // 5C half the view cone
    std::vector<AnimRange> animations;
    std::vector<AnimSound> sounds;
    std::vector<BodyPart> body_parts;

    void sync(StateIo& io);
    // Counted from 0; kNoFrame when the character has no such animation, as the original's functions give it.
    s32 first_frame(s32 anim) const;  // [80079934] - 1
    s32 last_frame(s32 anim) const;   // [80079974] - 1
};

constexpr int kMaxCharacters = 0x51;

}  // namespace blasto
