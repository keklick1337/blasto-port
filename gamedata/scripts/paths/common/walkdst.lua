-- Script walkdst (OBJ) of the item COMMON in PATHS.
-- Runs beside toside for enemies on foot: while the player is too near, the enemy walks backwards.
script("walkdst", "OBJ", function(self, s)
    -- s[-2]: the square of the distance that is too near. s[-1]: animation of shooting, not used here.
    s:reserve(2)
    s:set_script_name("chkdist")
    while true do
        if self.player_distance_squared < s[-2] then
            -- Walls count now. script_short_b: step of the fight; 3 = goes back.
            self.collision_mask = self.collision_mask | 1
            self.script_short_b = 3
            -- A little faster each time, down to -10.
            if -10 < self.forward_speed then
                self.forward_speed = self.forward_speed - 2
            end
        end
        s:wait(2)
    end
end)
