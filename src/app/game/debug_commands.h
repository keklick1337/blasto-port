// The console's side of the debug aids: each command does what the entry of the debug menu with the same meaning does.
#pragma once

#include "app/game/debug_aids.h"
#include "app/game/debug_view.h"
#include "engine/console/registry.h"

#include <functional>
#include <string_view>

namespace blasto::app {

// All of it outlives the commands.
struct DebugDoors {
    DebugAids& aids;
    DebugPicture& picture;
    std::function<World*()> world;  // that is played; null: none
    std::function<sh::Result<void>(std::string_view page)> open_menu;
};

void add_debug_commands(sh::console::Registry& commands, DebugDoors doors);

}  // namespace blasto::app
