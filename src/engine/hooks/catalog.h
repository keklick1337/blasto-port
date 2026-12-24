// The events a program emits on the hook bus: names, whether a handler may cancel them, and their fields. The single
// list the console trace, the docs and the tests read. The game registers its own at start.
#pragma once

#include <span>
#include <string_view>
#include <vector>

namespace sh::hooks {

struct FieldInfo {
    std::string_view key;
    std::string_view type;  // "string", "int", "number", "bool"
    bool modifiable = false;
    std::string_view about;
};

struct EventInfo {
    std::string_view name;
    bool cancellable = false;
    std::span<const FieldInfo> fields;
    std::string_view about;
};

// Adds events (an event named again replaces the earlier entry). The texts must live as long as the program: string
// literals and static arrays.
void register_events(std::span<const EventInfo> events);

const std::vector<EventInfo>& catalog();
const EventInfo* find_event(std::string_view name);

}  // namespace sh::hooks
