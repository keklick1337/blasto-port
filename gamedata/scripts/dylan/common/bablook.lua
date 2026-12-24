-- Script bablook (OBJ) of the item COMMON in DYLAN.
-- A babe turns her head after the player while he is in front of her. Started by the script BABE.
script("bablook", "OBJ", function(self, s)
    -- s[-1]: where the player is, as an angle from the direction of her body
    s:reserve(1)
    self.look_bone = 892412788 -- the name "t#15" as a number
    while true do
        local yaw_to_player = self:angle_to(game.player)
        s[-1] = yaw_to_player - self.rot_y & 4095
        -- More than about 45 degrees (4096 = a full turn) to a side: she looks straight ahead.
        if s[-1] < 3500 and s[-1] > 500 then
            s[-1] = 0
        end
        self:look_at_yaw(s[-1] + self.rot_y + 200)
        s:wait(20)
    end
end)
