#include "engine/hooks/catalog.h"

namespace sh::hooks {

namespace {

std::vector<EventInfo>& events_list() {
    static std::vector<EventInfo> list;
    return list;
}

}  // namespace

void register_events(std::span<const EventInfo> events) {
    for (const EventInfo& e : events) {
        bool replaced = false;
        for (EventInfo& have : events_list()) {
            if (have.name == e.name) {
                have = e;
                replaced = true;
            }
        }
        if (!replaced) {
            events_list().push_back(e);
        }
    }
}

const std::vector<EventInfo>& catalog() { return events_list(); }

const EventInfo* find_event(std::string_view name) {
    for (const EventInfo& e : events_list()) {
        if (e.name == name) {
            return &e;
        }
    }
    return nullptr;
}

}  // namespace sh::hooks
