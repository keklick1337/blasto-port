-- Script STMROCK (OBJ) of the item COMMON in MATT.
-- A steam vent or rock in the desert (DESERT1, DESRTANT). Loads the item that belongs to the level and goes on with the
-- script stmrock in it.
script("STMROCK", "OBJ", function(self, s)
    -- Level 7 is DESERT1.
    if self.level.level_id ~= 7 then
        s:load_module_item("", "DESERTA", 1)
    else
        s:load_module_item("", "DESERT1", 1)
    end
    self:spawn("stmrock")
end)
