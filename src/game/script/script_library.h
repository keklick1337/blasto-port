#pragma once

#include "game/state_io.h"

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace blasto {

// Code addresses from here on are those of the COMMON item of the running script's module.
constexpr s32 kCommonCode = 0x100000;

struct ScriptEntry {
    Name8 name;
    Name8 kind;     // OBJ, GLOBAL, LEVEL, COMMON, TAGGED
    s32 start = 0;  // code range within the item
    s32 size = 0;
    std::string file;  // "scripts/matt/pear/cop.lua"
    // The addresses its code begins and goes on at, in the order of the file (script_form.h). They are those of the
    // original, so that saved games and comparisons with it hold; a file with more or fewer places gets others.
    std::vector<s32> points;
    int function = 0;                                // Lua registry reference: 0 = not read yet, -1 = failed
    bool hand_written = false;                       // its addresses count from 0
    bool any_address = false;                        // `function` looks at s.pc itself
    std::vector<std::pair<s32, int>> code;           // by address: the function that goes on there
    std::vector<std::pair<std::string, s32>> parts;  // code with a name: part.hit

    int function_at(s32 address) const;  // 0 = none
};

constexpr u8 kItemRequested = 2;

// A part of a module that is loaded and forgotten as a whole. The item COMMON of each module is always there.
struct ScriptItem {
    Name8 name;
    s32 module = 0;  // 1-based
    s32 common = 0;  // number of the COMMON item of its module
    std::vector<ScriptEntry> entries;
    // State:
    s32 use_count = 0;  // running scripts and triggers that refer to it
    u8 loaded = 0;      // 1 its scripts can be started, kItemRequested: from the next frame on
    u8 unload_when_unused = 0;

    // The entry a code address belongs to, -1 = none.
    int entry_at(s32 pc) const;
    // The same for the same scripts at the same places.
    u32 signature() const;
};

struct ScriptModule {
    std::string name;
    std::vector<s32> items;  // numbers, in the order of the file
    s32 common = 0;
    u8 unloaded = 0;  // state: unload_module
};

// The modules, items and scripts there are, from the files scripts/<module>/module.lua and the hand-written scripts.
// Items have numbers from 1.
class ScriptLibrary {
public:
    s32 add_module(std::string name);
    s32 add_item(s32 module, Name8 name);
    void finish_module(s32 module);  // all items are there: COMMON is found and loaded

    ScriptItem& item(s32 number) { return items_[static_cast<std::size_t>(number - 1)]; }
    const ScriptItem& item(s32 number) const { return items_[static_cast<std::size_t>(number - 1)]; }
    ScriptModule& module(s32 number) { return modules_[static_cast<std::size_t>(number - 1)]; }
    const ScriptModule& module(s32 number) const { return modules_[static_cast<std::size_t>(number - 1)]; }
    s32 item_count() const { return static_cast<s32>(items_.size()); }
    s32 module_count() const { return static_cast<s32>(modules_.size()); }

    struct Location {
        s32 item = 0;  // 0 = not found
        s32 entry = 0;
        explicit operator bool() const { return item != 0; }
    };
    // Looks through the loaded items: the newest module first, within a module the last item first. An empty kind fits
    // every script. Case matters.  // [8006308C, 80062F9C]
    Location find_script(Name8 name, Name8 kind = {}) const;
    // For levels of mods, whose scripts do not load the items that their placements need: loads the item with this
    // script, until it is no longer used, when no loaded one has it.
    void provide_script(Name8 name, Name8 kind);
    s32 find_module(std::string_view name) const;  // 0 = none  // [80062294]
    s32 find_item(s32 module, Name8 name) const;   // 0 = none  // [80061FF8]

    void acquire(s32 item) { ++this->item(item).use_count; }  // [80061F70]
    void release(s32 item);                                   // [80061F94]

    void deliver_requested();  // what was asked for in the last frame has come from the disc
    // These come later, as the disc of the original was slower (LoadPlan).
    void hold(std::vector<Name8> items) { held_ = std::move(items); }

    void sync(StateIo& io);

private:
    std::vector<ScriptModule> modules_;
    std::vector<ScriptItem> items_;
    std::vector<Name8> held_;
};

}  // namespace blasto
