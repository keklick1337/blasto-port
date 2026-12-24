-- Script PEART (OBJ) of the item TINYM in PATHS.
-- The figure that takes the place of a PEAR creature while the giant TINYM eats it. It only stands there; what happens
-- to it is done by the parts be_pulled_in, vanish_after and lose_head of the script TINYM, which run on it.
script("PEART", "OBJ", function(self, s)
    s:reserve(1)
    s:call(at("setupAI"))
    self.collision_mask = 4
    -- 0x10000: runs its animation.
    self:replace_sense_flags(65536)
    self.gravity = 0
end)
