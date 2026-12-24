-- Script RockCam (OBJ) of the item DESERT1 in MATT.
-- The camera of the scene in which a boulder falls (BIGROCK, its creator). BIGROCK puts it in the middle of the
-- way; from there it goes 7000 to the side and films until BIGROCK removes it.
script("RockCam", "OBJ", function(self, s)
    self:set_turn_divisor(1) -- turns at once
    self:replace_sense_flags(131088) -- 0x20010: turns to its target, stays when the player is far away
    self:turn_to_point(self.creator.pos_x, self.creator.pos_y, self.creator.pos_z)
    s:wait(1)
    -- One tick with this speed to the side is the whole move.
    self.local_vel_x = 7000
    s:wait(1)
    self.local_vel_x = 0
    while true do
        self:take_over_camera()
        s:wait(1)
    end
end)
