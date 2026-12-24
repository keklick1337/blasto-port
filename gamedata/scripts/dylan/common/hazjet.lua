-- Script HAZJET (OBJ) of the item COMMON in DYLAN.
-- The object MOVJET1 of SPORT2, which moves to and fro between its marks.
script("HAZJET", "OBJ", function(self, s)
    -- The script itself is in the item SPORT: loads it and starts "hazjet" there.
    s:load_module_item("", "SPORT", 1)
    self:spawn("hazjet")
end)
