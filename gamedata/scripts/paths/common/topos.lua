-- Script topos (OBJ) of the item COMMON in PATHS.
-- A subroutine: moves the actor in a straight line to a place in a given time, through everything in its way.
-- Arguments: s[-8], s[-7], s[-6] = x, y, z of the place, s[-5] = ticks. Result: 1.
script("topos", "OBJ", function(self, s)
    -- s[-4]: ticks gone by. s[-3], s[-2], s[-1]: x, y, z of the start.
    s:reserve(8)
    s[-3] = self.pos_x
    s[-2] = self.pos_y
    s[-1] = self.pos_z
    s[-4] = 0
    while s[-4] < s[-5] do
        self.pos_x = s[-3] + idiv(i32(i32(s[-8] - s[-3]) * s[-4]), s[-5])
        self.pos_y = s[-2] + idiv(i32(i32(s[-7] - s[-2]) * s[-4]), s[-5])
        self.pos_z = s[-1] + idiv(i32(i32(s[-6] - s[-1]) * s[-4]), s[-5])
        s[-4] = s[-4] + 1
        s:wait(1)
    end
    self.pos_x = s[-8]
    self.pos_y = s[-7]
    self.pos_z = s[-6]
    return s:ret(1)
end)
