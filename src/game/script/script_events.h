#pragma once

#include "game/state/types.h"

#include <string_view>

// Numbers and names of the scripts' events (events.def): scripts.raise_event(actor.self, script_event::hit, other.id)
namespace blasto::script_event {

#define BL_SCRIPT_EVENT(number, name, meaning) inline constexpr s32 name = number;
#include "game/script/events.def"

constexpr std::string_view name_of(s32 event) {
    switch (event) {
#define BL_SCRIPT_EVENT(number, name, meaning) \
    case number:                               \
        return #name;
#include "game/script/events.def"
        default:
            return {};
    }
}

}  // namespace blasto::script_event
