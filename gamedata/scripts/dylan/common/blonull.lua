-- Script blonull (OBJ) of the item COMMON in DYLAN.
-- For objects of the level file that have no script of their own: they stand still. Started by the game.
script("blonull", "OBJ", function(self, s)
    game.no_operation_90()
    self.rot_y = 0
    self.no_object_collision = 0 -- others collide with it
end)
