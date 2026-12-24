#pragma once

#include "formats/common/status.h"
#include "game/world.h"

#include <string>
#include <string_view>
#include <vector>

namespace blasto {

// When the original had what it loads from the disc. The port has a level at once; a run that is compared with the
// original tick by tick follows a plan that tools/oracle/load_plan.py wrote down (the format is explained there), so
// that things appear in the same ticks and everything after them is the same.
struct LoadPlan {
    enum class What : u8 {
        Level,
        Model,
        Gone,
        Made,
        Unmade,
        Place,
        Asked,
        Loaded,
        Cell,
        Drawn,
        NoCell,
        Wait,
        Mute,
        Unsaid,
        Busy,
        Bare,
        Open,
        Late,
        Unread,
        Shut
    };
    struct Entry {
        s32 tick = 0;
        Phase phase = Phase::Portals;
        What what = What::Model;
        Name8 name;                   // all but the cells
        s32 level = 0, x = 0, z = 0;  // Place: x is the index of the placement; Bare: the emitter
    };
    std::vector<Entry> entries;  // in the order in which they happen

    static sh::Result<LoadPlan> parse(std::string_view text);
    // The original stood still in this tick.
    bool waits(s32 tick) const;
    // The disc was at work when a player who was set back waited for it.
    bool loads(s32 tick) const;
    // Nothing could be said in this tick: the files of the speech were not open, or the disc was at work.
    bool mute(s32 tick) const;
    // The map did not open: it only does while the original draws into the first of its two pictures.
    bool late(s32 tick) const;
    // The map is still open: it closes in a later tick.
    bool map_stays(s32 tick) const;
    // The emitters whose texture was not there yet, one bit each.
    u32 bare(s32 tick) const;
    // The module items whose scripts were asked for and not there yet.
    std::vector<Name8> unread(s32 tick) const;
};

}  // namespace blasto
