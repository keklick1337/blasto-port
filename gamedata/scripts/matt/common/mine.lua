-- Script MINE (OBJ) of the item COMMON in MATT.
-- The weakest of the three flying mines (SPORT2, SPORT3). What they do is in DEFMINE and spat.
script("MINE", "OBJ", function(self, s)
    self.damage = 400
    -- Grade of the mine, 0 to 2: how sharply it turns to the player and how it gets up speed.
    self.script_int_c = 0
    return s:jump(at("DEFMINE"))
end)
