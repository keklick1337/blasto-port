-- Script savepnt (OBJ) of the item COMMON in DYLAN.
-- A save point: opens the save screen when the player comes to a stop on it.
script("savepnt", "OBJ", function(self, s)
    self.pos_y = self.pos_y - idiv(self.height, 2)
    self.draw_depth_offset = -64
    s:wait(20)
    -- script_int_a: when he last stood still on it. At first now: who begins here does not save at once.
    self.script_int_a = game.game_time
    self:on_event(part.on_touched_ground, event.touched_ground, 1)
end)

-- Something is on it, s[-1] says who. Runs in every tick.
function part.on_touched_ground(self, s)
    s:reserve(1)
    if game.player ~= s[-1] then
        return
    end
    -- In spite of its name this is 1 when the player stands idle.
    if game.is_player_firing() == 0 then
        return
    end
    -- He has been standing here: no new screen before he walked or was away for 20 ticks.
    if i32(game.game_time - self.script_int_a) < 20 then
        self.script_int_a = game.game_time
        return
    end
    self.script_int_a = game.game_time
    game.save_game()
end
