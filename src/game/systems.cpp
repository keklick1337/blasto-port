#include "game/actors/actors.h"
#include "game/effects/effects.h"
#include "game/hud/menus.h"
#include "game/level/level_system.h"
#include "game/player/player_system.h"
#include "game/script/script_commands.h"
#include "game/sound/sound_system.h"
#include "game/weapons/weapons.h"
#include "game/world.h"

namespace blasto {

// The one place that knows all parts of the game. The order of the entries is the order of their functions within a
// phase and of their data in a stored state.
void register_systems(World& world) {
    register_script_commands(world);
    register_actors(world);
    register_level(world);
    register_player(world);
    register_weapons(world);
    register_effects(world);
    register_menus(world);
    register_sound(world);  // after the parts that move and draw the actors
}

}  // namespace blasto
