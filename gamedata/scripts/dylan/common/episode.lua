-- Script EPISODE (OBJ) of the item COMMON in DYLAN.
-- The picture that stands before the camera at the beginning of a level (makepis) or when the game is over (gamover):
-- it grows, stays while the texts are shown, and shrinks away.
script("EPISODE", "OBJ", function(self, s)
    -- s[-1]: size in percent, 0 at first
    s:reserve(1)
    self.screen_space = 1 -- placed before the camera, not in the world
    self.pos_x = 0
    self.pos_y = -50
    self.rot_x = 0
    self.rot_y = 0
    self.rot_z = 0
    -- vector_a: the full size (4096 = 1.0)
    self.vector_a_x = 2048
    self.vector_a_z = 2048
    self.vector_a_y = 1024
    self.scale_x = 0
    self.scale_y = 0
    self.scale_z = 0
    -- Grows a little past its full size, then goes back to it.
    while s[-1] <= 110 do
        self.scale_x = idiv(i32(self.vector_a_x * s[-1]), 100)
        self.scale_y = idiv(i32(self.vector_a_y * s[-1]), 100)
        self.scale_z = idiv(i32(self.vector_a_z * s[-1]), 100)
        s[-1] = s[-1] + 10
        s:wait(1)
    end
    self.scale_x = self.vector_a_x
    self.scale_y = self.vector_a_y
    self.scale_z = self.vector_a_z
    -- Bit 512: the picture is on its way; bit 1024: the texts of the title may come. The game stands still then, so the
    -- wait lasts until they are over.
    game.title_state = game.title_state & -513
    game.title_state = game.title_state | 1024
    s:wait(1)
    while s[-1] >= 0 do
        self.scale_x = idiv(i32(self.vector_a_x * s[-1]), 100)
        self.scale_y = idiv(i32(self.vector_a_y * s[-1]), 100)
        self.scale_z = idiv(i32(self.vector_a_z * s[-1]), 100)
        s[-1] = s[-1] - 10
        s:wait(1)
    end
    self:remove_self()
end)
