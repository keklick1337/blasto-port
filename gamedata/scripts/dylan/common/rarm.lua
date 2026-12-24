-- Script RARM (OBJ) of the item COMMON in DYLAN.
-- The object SWING1 of FORT1: turns all the time, with a sound. LARM is the same for SWING2, a little slower.
script("RARM", "OBJ", function(self, s)
    self:start_loop_sound(game.get_ambient_sound_bank(), 26, 2112)
    while true do
        self.rot_y = self.rot_y + 10 -- 4096 = a full turn: 14 seconds
        s:wait(1)
    end
end)
