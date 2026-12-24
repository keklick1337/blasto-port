-- Script SPIN (OBJ) of the item COMMON in DYLAN.
-- The object SPINR11 of SPORT3. It turns to one side or the other when its marked surfaces are touched (SPINMSG).
script("SPIN", "OBJ", function(self, s)
    -- The script itself is in the item SPORT: loads it and starts "spin" there.
    s:load_module_item("", "SPORT", 1)
    self:spawn("spin")
end)
