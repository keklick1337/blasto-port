-- Script BABEANT (OBJ) of the item COMMON in PATHS.
-- Babe 16 in the caves (DESRTANT), who can fall to the ant wizard. This is only the starter: it loads her real
-- script BABANTM. She stays invisible; BABANTM decides when she is seen.
script("BABEANT", "OBJ", function(self, s)
    self.hidden = 1
    s:load_module_item("PATHS", "BABANTM", 1)
    self:spawn("BABANTM")
end)
