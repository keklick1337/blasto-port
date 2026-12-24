#pragma once

#include "scripts/gp_module.h"
#include "scripts/names.h"

#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace blasto::scripts {

// What is known about the code before an instruction runs, on every way that leads to it.
struct CodeState {
    // The object the commands work on: the first is the one the code began with, further ones come from `with`.
    std::vector<Owner> subjects;
    bool subject_is_owner = false;  // the first one is the script's own object
    bool in_subroutine = false;     // may be reached by a call
    std::optional<int> result;      // the accumulator, when it is a known number: `while (1)` of the original source
};

struct CodeInfo {
    std::optional<GpInstruction> instruction;
    std::optional<CodeState> state;   // empty: never reached
    bool result_live_before = false;  // the accumulator is read before it is written
    bool result_live_after = false;
};

// An item with everything the translation of its scripts needs.
struct ItemInfo {
    const GpItem* item = nullptr;
    const ItemInfo* common = nullptr;         // of the module; itself for COMMON
    std::vector<CodeInfo> code;               // by address
    std::map<int, std::string> entry_points;  // addresses the interpreter starts or goes on at, and why
    std::map<int, std::string> part_names;    // of the code that starts there: other scripts, events, subroutines
    std::vector<std::string> notes;           // what looked odd

    const CodeInfo* at(int pc) const {
        return pc >= 0 && pc < static_cast<int>(code.size()) ? &code[static_cast<std::size_t>(pc)] : nullptr;
    }
    // The script an address belongs to, null = none.
    const GpEntry* entry_at(int pc) const;
};

// Analyses all items of a module. The result refers to `items`.
sh::Result<std::vector<ItemInfo>> analyse(const std::vector<GpItem>& items);

// The object behind a variable of 16 or 32 bits that holds a reference.
Owner owner_of_variable(const GpArg& arg, Owner subject);

// Which of its `count` arguments the code at `target` writes: bit 0 = the first pushed.
std::uint32_t written_arguments(const ItemInfo& info, int target, int count);

// How an instruction uses the accumulator.
bool uses_result(int command);
bool sets_result(const GpInstruction& instruction);

}  // namespace blasto::scripts
