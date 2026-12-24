-- Script shokBak (OBJ) of the item COMMON in MATT.
-- Throws the player or an enemy back from a force field he touched. s[-5], s[-4]: x and z of the place he touched.
-- s[-3], s[-2]: the velocity. s[-1]: frames left.
script("shokBak", "OBJ", function(self, s)
    s:reserve(5)
    self:stop_script("shokBak")
    s:set_script_name("shokBak")
    -- Away from the place, with half of the distance per frame.
    s[-3] = sar(i32(self.pos_x - s[-5]), 1)
    s[-2] = sar(i32(self.pos_z - s[-4]), 1)
    s[-1] = 4
    -- 4 frames, an eighth slower each time.
    while true do
        local frames_left = s[-1]
        s[-1] = s[-1] - 1
        if frames_left == 0 then
            break
        end
        self.vel_x = s[-3]
        self.vel_z = s[-2]
        s[-3] = s[-3] - sar(s[-3], 3)
        s[-2] = s[-2] - sar(s[-2], 3)
        s:wait(1)
    end
end)
