-- Script toplayr (OBJ) of the item COMMON in PATHS.
-- A subroutine for flying enemies (plyrwp): flies to a place beside the player. The place is worked out once at the
-- start and does not follow him.
-- Arguments: s[-7], s[-6], s[-5] = x, y, z of the place in the player's own axes, s[-4] = ticks the way should take.
script("toplayr", "OBJ", function(self, s)
    -- s[-3], s[-2], s[-1]: not used.
    s:reserve(7)
    self.object_a = game.player
    -- work_vector: turned by the player's yaw, then moved to where he is.
    self.work_vector_x = s[-7]
    self.work_vector_y = s[-6]
    self.work_vector_z = s[-5]
    self:rotate_vector(0, self.object_a.rot_y, 0)
    self.work_vector_x = self.work_vector_x + self.object_a.pos_x
    self.work_vector_y = self.work_vector_y + self.object_a.pos_y
    self.work_vector_z = self.work_vector_z + self.object_a.pos_z
    s:push(self.work_vector_x, self.work_vector_y, self.work_vector_z, s[-4])
    s:call(at("toposv"), 4)
    -- Always 1.
    local arrived = s.result
    return s:ret(arrived)
end)
