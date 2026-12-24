// The first moments of a level, which nobody is to see.
#pragma once

#include "game/state/game_state.h"

namespace blasto::view {

// The original keeps the loading picture and then black for the first ticks of a level, while its script sets the
// camera and the light: the first picture of the world is that of this frame, in which GameState::game_time begins.
constexpr s32 kFirstPicture = 22;

// After a tick: is there a picture of the world?
inline bool world_shows(const GameState& game) { return game.frame >= kFirstPicture; }

// FrameTime::alpha of the picture. The first one stands: the tick before it was never seen.
inline float opening_alpha(const GameState& game, float alpha) { return game.frame <= kFirstPicture ? 1.f : alpha; }

}  // namespace blasto::view
