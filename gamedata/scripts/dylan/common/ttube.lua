-- Script TTUBE (TAGGED) of the item COMMON in DYLAN.
-- A transport tube of SPORT1 and SPORT2: who stands on one end for a moment is carried up or down to the other.
script("TTUBE", "TAGGED", function(self, s)
    -- The script itself is in the item SPORT: loads it and starts "ttube" there.
    s:load_module_item("", "SPORT", 1)
    self:spawn("ttube")
end)
