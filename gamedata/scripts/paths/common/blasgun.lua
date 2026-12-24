-- Script blasgun (OBJ) of the item COMMON in PATHS.
-- A weapon in somebody's hand. addgun, getgun and BLAS667 start it on the model of the weapon, whose parent is the
-- one who holds it.
script("blasgun", "OBJ", function(self, s)
    self.damage = 100
    self:attach_to_bone(self.parent, 32, 0) -- bone 32 is the hand, slot 0 the gun
    self.no_object_collision = 1
end)
