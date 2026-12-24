-- Script lookdn1 (OBJ) of the item COMMON in PATHS.
-- Turns the head of a flying enemy to one side: 700 (about 61 degrees) to the negative side of its body while it is
-- idle, to the player otherwise. When the head has arrived, lookup1 does the same for the other side, so that the two
-- take turns. No other script starts them.
script("lookdn1", "OBJ", function(self, s)
    -- s[-1]: 1 in the first round of the loop only.
    s:reserve(1)
    s[-1] = 1
    -- Sense 32: look_bone turns to the look target.
    self:set_sense_flags(32)
    game.debug_print("dec")
    while true do
        -- script_short_a: 1 = idle (set by DoIdle), 2 = after the player (DoChase).
        -- script_int_a: the height at which a hovering actor stays, here 500 above the player or above its home.
        if self.script_short_a ~= 1 then
            self.script_int_a = game.get_player_y() - 500
            self:look_at_player()
        else
            self.script_int_a = self.home_pos_y - 500
            self:look_at_yaw(4095 & self.rot_y - 700)
        end
        s:wait(1)
        -- Set once, a tick later, so that the event of the last turn does not count. This loop goes on all the same.
        if s[-1] ~= 0 then
            self:on_event(at("lookup1"), event.looks_at_target)
        end
        s[-1] = 0
    end
end)
