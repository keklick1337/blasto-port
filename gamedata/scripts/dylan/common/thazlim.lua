-- Script THAZLIM (TAGGED) of the item COMMON in DYLAN.
-- Marks the two ends of something in SPORT2: the places of its first two polygons are kept as the shared values HAZX0,
-- HAZY0, HAZZ0 and HAZX1, HAZY1, HAZZ1.
script("THAZLIM", "TAGGED", function(self, s)
    -- The script itself is in the item SPORT: loads it and starts "thazlim" there.
    s:load_module_item("", "SPORT", 1)
    self:spawn("thazlim")
end)
