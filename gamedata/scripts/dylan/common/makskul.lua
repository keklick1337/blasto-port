-- Script makskul (OBJ) of the item COMMON in DYLAN.
-- Runs on the player when he has lost a life: makes the skull that comes towards the camera.
script("makskul", "OBJ", function(self, s)
    self:spawn_actor("SKULL", "skull")
end)
