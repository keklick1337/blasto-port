-- Script TSPNROK (TAGGED) of the item COMMON in MATT.
-- A part of the turning rocks in SPIRE1 that turns them when it is shot at. Loads the item of the level and goes on
-- with the script tspnrok in it.
script("TSPNROK", "TAGGED", function(self, s)
    s:load_module_item("", "SPIRE1", 1)
    self:spawn("tspnrok")
end)
