-- Script PEAR (OBJ) of the item COMMON in PATHS.
-- The pear-shaped aliens on foot (models PEAR, PEAR1, PEAR2, PEAR3), the most common enemies of the game. All they do
-- is in walker; how they fight is said by param_a of the placement, see DoChase.
script("PEAR", "OBJ", function(self, s)
    self:spawn("walker")
end)
