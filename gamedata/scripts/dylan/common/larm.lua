-- Script LARM (OBJ) of the item COMMON in DYLAN.
-- The object SWING2 of FORT1: turns all the time, with a sound. RARM is the same for SWING1, a little faster.
script("LARM", "OBJ", function(self, s)
    self:start_loop_sound(game.get_ambient_sound_bank(), 26, 2112)
    while true do
        self.rot_y = self.rot_y + 8 -- 4096 = a full turn: 17 seconds
        s:wait(1)
    end
end)
