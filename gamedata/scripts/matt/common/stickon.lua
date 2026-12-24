-- Script stickon (OBJ) of the item COMMON in MATT.
-- Hangs the actor on a bone of its parent: 2 is bone number 1, 0 the place for a gun. No script of the game uses it.
script("stickon", "OBJ", function(self, s)
    self:attach_to_bone(self.parent, 2, 0)
end)
