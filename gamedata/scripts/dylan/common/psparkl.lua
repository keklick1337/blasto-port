-- Script PSPARKL (TAGGED) of the item COMMON in DYLAN.
-- Four small lights, one on each of the first four polygons of the marked part.
script("PSPARKL", "TAGGED", function(self, s)
    -- The script itself is in the item SPORT: loads it and starts "psparkl" there.
    s:load_module_item("", "SPORT", 1)
    self:spawn("psparkl")
end)
