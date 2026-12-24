// The hook bus for scripts:
//
//   local token = hooks.on("player.hurt", function(e) e.damage = e.damage // 2 end, {priority = 10, id = "armour"})
//   hooks.on("door.open", function(e) if e.id == 3 then return false end end)   -- false cancels, where the event allows
//   hooks.off(token)
//
// The handler's table holds the event's fields; changed ones are written back unless they are read-only. A handler
// belongs to the mod whose file registered it.
#pragma once

#include "engine/hooks/hook_bus.h"

#include <string>

namespace sh::script {

class State;

class HookBinding {
public:
    // Both must outlive this object; its end takes the script's handlers off the bus.
    HookBinding(State& state, hooks::Bus& bus);
    ~HookBinding();
    HookBinding(const HookBinding&) = delete;
    HookBinding& operator=(const HookBinding&) = delete;

    hooks::Token on(const std::string& event, int function, hooks::HandlerOptions options);  // a registry reference
    hooks::Bus& bus() { return bus_; }

private:
    void run(int function, hooks::Event& event);
    State& state_;
    hooks::Bus& bus_;
    std::string group_;
};

}  // namespace sh::script
