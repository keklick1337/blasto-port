-- Script FLSHMAP (TAGGED) of the item COMMON in DYLAN.
-- A picture on a wall that flashes, faster while the switch of its number is off.
script("FLSHMAP", "TAGGED", function(self, s)
    -- The script itself is in the item SPORT: loads it and starts "flshmap" there.
    s:load_module_item("", "SPORT", 1)
    self:spawn("flshmap")
end)
