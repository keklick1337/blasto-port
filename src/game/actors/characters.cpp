#include "game/actors/characters.h"

namespace blasto {

void CharacterDef::sync(StateIo& io) {
    io.sync(name);
    io.sync(weapons);
    io.sync(attack_frames);
    io.sync(size);
    io.sync(drag);
    io.sync(anim_speed);
    io.sync(blend_speed);
    io.sync(health);
    io.sync(touch_damage);
    io.sync(shot_damage);
    io.sync(active_range);
    io.sync(view_range);
    io.sync(touch_range);
    io.sync(shot_spread);
    io.sync(gravity);
    io.sync(view_angle);
    io.sync(animations);
    io.sync(sounds);
    io.sync(body_parts);
}

s32 CharacterDef::first_frame(s32 anim) const {
    for (const AnimRange& range : animations) {
        if (range.anim == anim) return range.first;
    }
    return kNoFrame;
}

s32 CharacterDef::last_frame(s32 anim) const {
    for (const AnimRange& range : animations) {
        if (range.anim == anim) return range.last;
    }
    return kNoFrame;
}

}  // namespace blasto
