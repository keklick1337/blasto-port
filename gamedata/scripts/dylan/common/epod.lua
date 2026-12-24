-- Script EPOD (OBJ) of the item COMMON in DYLAN.
-- The escape pod behind SPORT3 in which Blasto flies to the desert.
script("EPOD", "OBJ", function(self, s)
    -- Its scripts are in an item of their own: loads it and starts "Epod" there.
    s:load_module_item("", "EPODSEQ", 1)
    self:spawn("Epod")
end)
