#pragma once

#include "game/state_io.h"

namespace blasto {

// What happens at a point of a cut scene's voice: the event cutscene_cue with kind and value. The scripts of CHARDEF
// fill one table for each cut scene, SoundSystem keeps them.  // [D_801F5328 ..., records of 12 bytes]
struct CutsceneCue {
    s32 position = 0;  // sectors of the disc, 150 a second
    s32 kind = 0;
    s32 value = 0;  // kind 5: action in bits 0-4, then 9, 9 and 9 bits of numbers
    void sync(StateIo& io) { io.sync(position), io.sync(kind), io.sync(value); }
    bool operator==(const CutsceneCue&) const = default;
};
constexpr s32 kCutscenes = 9;

}  // namespace blasto
