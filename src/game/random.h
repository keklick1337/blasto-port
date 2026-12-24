#pragma once

#include "game/state/types.h"

namespace blasto {

// rand() of the PlayStation library: the simulation's only source of chance. Calls must happen in the same order as in
// the original. Effects that do not feed back into the simulation use the view's own generator.
class Random {
public:
    s32 next() {  // 0 .. 32767
        state_ = state_ * 0x41C64E6Du + 12345u;
        return static_cast<s32>((state_ >> 16) & 0x7FFF);
    }
    // rand() % count as the original writes it; 0 when count is 0.
    s32 below(s32 count) { return count == 0 ? 0 : next() % count; }

    u32 state() const { return state_; }
    void seed(u32 state) { state_ = state; }
    template <class Io>
    void sync(Io& io) {
        io.sync(state_);
    }

private:
    u32 state_ = 0;
};

}  // namespace blasto
