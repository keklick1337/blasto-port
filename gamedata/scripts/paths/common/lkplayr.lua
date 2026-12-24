-- Script lkplayr (OBJ) of the item COMMON in PATHS.
-- Turns an actor to a point beside Blasto. No script starts it.
-- Arguments: s[-6], s[-5], s[-4] the point as Blasto sees it (x, y, z). s[-3] to s[-1] are not used.
script("lkplayr", "OBJ", function(self, s)
    s:reserve(6)
    self.object_a = game.player
    self.work_vector_x = s[-6]
    self.work_vector_y = s[-5]
    self.work_vector_z = s[-4]
    self:rotate_vector(0, self.object_a.rot_y, 0) -- turns work_vector the way he looks
    self.work_vector_x = self.work_vector_x + self.object_a.pos_x
    self.work_vector_y = self.work_vector_y + self.object_a.pos_y
    self.work_vector_z = self.work_vector_z + self.object_a.pos_z
    self:turn_to_point(self.work_vector_x, self.work_vector_y, self.work_vector_z)
end)
