-- Script SITLOG (OBJ) of the item COMMON in DYLAN.
-- The same as BNCBLK: swings when the player lands on it. No level of the disc has one.
script("SITLOG", "OBJ", function(self, s)
    return s:jump(at("BNCBLK"))
end)
