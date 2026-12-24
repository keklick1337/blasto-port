-- Script ARABKFC (OBJ) of the item COMMON in PATHS.
-- The sheik on his big bird, the boss of DESERT1. This is only the starter: it waits, invisible, until Blasto
-- comes near the door, stops him and loads the real script AKFC.
script("ARABKFC", "OBJ", function(self, s)
    local fight_begun
    s:reserve(1)
    -- The shared value ARABGO exists once the fight has begun (AKFC makes it). s[-1]: its value, not used.
    fight_begun, s[-1] = self:get_shared_value("ARABGO", 0)
    if fight_begun ~= 0 then
        self:remove_self_with_respawn(-1)
    end
    self:hold_texture("SHEIK")
    self.hidden = 1
    game.unload_unused_models()
    self:replace_sense_flags(4) -- only: is the player in reach
    self:on_event(part.on_player_in_reach, event.player_in_reach)
    game.debug_print("loaded ", "section AKFC")
end)

-- Blasto is there: he stands still and cannot move while the scene is loaded. AKFC goes on from here.
function part.on_player_in_reach(self, s)
    local player
    game.debug_print("start ", "section AKFC", " hear blasto")
    self.object_a = game.player
    game.controls_locked = 1
    player = s:with(self.object_a)
    player:set_anim(0)
    player = s:end_with()
    self.object_a.move_speed = 0
    if s:is_script_loaded("AKFC") == 0 then
        s:load_module_item("PATHS", "AKFC", 1)
    end
    self:spawn("AKFC")
end
