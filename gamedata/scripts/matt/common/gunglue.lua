-- Script gunglue (OBJ) of the item COMMON in MATT.
-- Fixes a gun to bone 33 of the actor it hangs on (the number given is the bone + 1; 0 is the place for a gun). No
-- script of the game starts it; the player's guns use "blasgun" with bone 31.
script("gunglue", "OBJ", function(self, s)
    self:attach_to_bone(self.parent, 34, 0)
end)
