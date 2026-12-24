-- Script BOBLOG (OBJ) of the item COMMON in DYLAN.
-- The object BOB3 in FORT8. It is the same as BNCBLK: it swings when the player lands on it.
script("BOBLOG", "OBJ", function(self, s)
    return s:jump(at("BNCBLK"))
end)
