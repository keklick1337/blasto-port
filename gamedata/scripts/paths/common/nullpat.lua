-- Script nullpat (OBJ) of the item COMMON in PATHS.
-- An actor without any behaviour: it only falls and slows down. Used by nothing in the game.
script("nullpat", "OBJ", function(self, s)
    -- Of its speed 1/8 is left each tick along x and z, all of it (4096) along y.
    self.drag_x = 512
    self.drag_y = 4096
    self.drag_z = 512
    self.gravity = 12
    -- The script stays alive without doing anything.
    while true do
        s:wait(1)
    end
end)
