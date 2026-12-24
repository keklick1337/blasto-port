-- Script ANTWIZ (OBJ) of the item COMMON in PATHS.
-- The ant wizard in the caves (DESRTANT). This is only the starter: it loads his real script ANTWIZM, invisible until
-- that is there.
script("ANTWIZ", "OBJ", function(self, s)
    self.hidden = 1
    s:load_module_item("PATHS", "DESERTA", 1)
    self:spawn("ANTWIZM")
    self.hidden = 0
end)
