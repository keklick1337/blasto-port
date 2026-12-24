// The frame counter in the corner: 0 off, 1 frames a second, 2 times and counts, 3 also the profiler's sections and a
// graph of the last frames.
#pragma once

#include "engine/loop/profiler.h"
#include "render/frame/renderer.h"

#include <string>
#include <vector>

namespace sh::devtools {

// `extra`: lines of the caller below the frame's own (ticks, entities), from level 2 on.
void draw_stats(frame::Renderer& renderer, const loop::Profiler& profiler, const frame::FrameStats& stats, int level,
                const std::vector<std::string>& extra = {});

}  // namespace sh::devtools
