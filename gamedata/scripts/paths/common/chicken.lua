-- Script CHICKEN (OBJ) of the item COMMON in PATHS.
-- The chicken in the caves (DESRTANT) that the ant wizard makes out of a babe. This is only the starter: it stays
-- invisible and loads the real script CHICKEM.
script("CHICKEN", "OBJ", function(self, s)
    self.hidden = 1
    s:load_module_item("PATHS", "CHICKEM", 1)
    self:spawn("CHICKEM")
end)
