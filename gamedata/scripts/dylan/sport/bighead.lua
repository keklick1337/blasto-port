-- Script bighead (OBJ) of the item SPORT in DYLAN.
-- Blasto gets a big head for half a minute: one of the bonuses of the secret switches. Runs on the player.
-- Bone 18 grows from 1.0 (4096) to about 3.7 (15000), stays so and shrinks again.
-- s[-4], s[-3], s[-2]: speed of the growing in x, y, z; s[-1]: frames left.
script("bighead", "OBJ", function(self, s)
    s:reserve(4)
    self.scaled_bone = 18
    self.bone_scale_x = 4096
    self.bone_scale_y = 4096
    self.bone_scale_z = 4096
    -- Growing, one second. The speed always pulls towards the goal and overshoots, so the head wobbles like jelly.
    s[-1] = 30
    s[-4] = 512
    s[-3] = 512
    s[-2] = 512
    while true do
        local frames_left = s[-1]
        s[-1] = s[-1] - 1
        if frames_left == 0 then
            break
        end
        s[-4] = s[-4] + 1024 * sign(15000 - self.bone_scale_x)
        s[-3] = s[-3] + 1024 * sign(15000 - self.bone_scale_y)
        s[-2] = s[-2] + 1024 * sign(15000 - self.bone_scale_z)
        -- Not faster than 1.0 a frame.
        if i32(math.abs(s[-4])) > 4096 then
            s[-4] = sign(s[-4]) * 4096
        end
        if i32(math.abs(s[-3])) > 4096 then
            s[-3] = sign(s[-3]) * 4096
        end
        if i32(math.abs(s[-2])) > 4096 then
            s[-2] = sign(s[-2]) * 4096
        end
        self.bone_scale_x = self.bone_scale_x + s[-4]
        self.bone_scale_y = self.bone_scale_y + s[-3]
        self.bone_scale_z = self.bone_scale_z + s[-2]
        -- An eighth of what is left on top: this calms the wobbling.
        self.bone_scale_x = self.bone_scale_x + sar(15000 - self.bone_scale_x, 3)
        self.bone_scale_y = self.bone_scale_y + sar(15000 - self.bone_scale_y, 3)
        self.bone_scale_z = self.bone_scale_z + sar(15000 - self.bone_scale_z, 3)
        s:wait(1)
    end
    s:wait(1000)
    -- Shrinking, the same with the goal 4096.
    s[-1] = 30
    while true do
        local frames_left = s[-1]
        s[-1] = s[-1] - 1
        if frames_left == 0 then
            break
        end
        s[-4] = s[-4] + 1024 * sign(4096 - self.bone_scale_x)
        s[-3] = s[-3] + 1024 * sign(4096 - self.bone_scale_y)
        s[-2] = s[-2] + 1024 * sign(4096 - self.bone_scale_z)
        if i32(math.abs(s[-4])) > 4096 then
            s[-4] = sign(s[-4]) * 4096
        end
        if i32(math.abs(s[-3])) > 4096 then
            s[-3] = sign(s[-3]) * 4096
        end
        if i32(math.abs(s[-2])) > 4096 then
            s[-2] = sign(s[-2]) * 4096
        end
        self.bone_scale_x = self.bone_scale_x + s[-4]
        self.bone_scale_y = self.bone_scale_y + s[-3]
        self.bone_scale_z = self.bone_scale_z + s[-2]
        self.bone_scale_x = self.bone_scale_x + sar(4096 - self.bone_scale_x, 3)
        self.bone_scale_y = self.bone_scale_y + sar(4096 - self.bone_scale_y, 3)
        self.bone_scale_z = self.bone_scale_z + sar(4096 - self.bone_scale_z, 3)
        s:wait(1)
    end
    self.scaled_bone = 0 -- no bone is scaled any more
end)
