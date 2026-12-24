-- Script hideIt (OBJ) of the item COMMON in MATT.
-- Keeps a model out of sight. Models are attached with it only so that they are loaded: the weapons by powerup, the
-- three pears by xenomtc.
script("hideIt", "OBJ", function(self, s)
    self.hidden = 1
end)
