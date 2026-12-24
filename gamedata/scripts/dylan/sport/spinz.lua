-- Script SPINZ (OBJ) of the item SPORT in DYLAN.
-- A wheel that turns about its z axis under the feet of whoever stands on it, and swings back when nobody does.
-- "SPINMSG" on its surface tells it about the feet.
-- param_a: direction, 1 or -1, 0 = nobody there; param_b: when it was touched last; param_c: turn in each frame.
-- Waypoint 0 of the placement is no place here but that turn; without one it is 8 (0.7 degrees).
script("SPINZ", "OBJ", function(self, s)
    self.param_a = 0
    self.param_b = 0
    local turn_step = self:get_waypoint_id(0)
    self.param_c = turn_step
    if turn_step == 0 then
        self.param_c = 8
    end
    while true do
        s:wait(1)
        if self.param_a ~= 0 then
            -- Nobody for a second.
            if i32(game.game_time - self.param_b) > 30 then
                self.param_a = 0
            end
            self.rot_z = self.rot_z + i32(self.param_a * self.param_c)
        else
            -- Back, by a sixteenth of what is left in each frame.
            self.rot_z = self.rot_z + sar(-self.rot_z, 4)
        end
    end
end)
