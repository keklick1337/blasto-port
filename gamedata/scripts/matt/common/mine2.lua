-- Script MINE2 (OBJ) of the item COMMON in MATT.
-- The strongest of the three flying mines (SPORT2, SPORT3, FORT1). What they do is in DEFMINE and spat.
script("MINE2", "OBJ", function(self, s)
    self.damage = 1200
    -- Grade of the mine, 0 to 2: how sharply it turns to the player and how it gets up speed.
    self.script_int_c = 2
    return s:jump(at("DEFMINE"))
end)
