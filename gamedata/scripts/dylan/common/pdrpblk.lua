-- Script PDRPBLK (OBJ) of the item COMMON in DYLAN.
-- DROPBLK, but the block does not come back once it has fallen. No level of the disc has one.
script("PDRPBLK", "OBJ", function(self, s)
    self.script_short_c = 1 -- DROPBLK reads this at its end
    return s:become("DROPBLK")
end)
