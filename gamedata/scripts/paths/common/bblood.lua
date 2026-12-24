-- Script bblood (OBJ) of the item COMMON in PATHS.
-- Something that goes away by itself after 100 ticks; by its name a splash of blood. No script starts it.
script("bblood", "OBJ", function(self, s)
    s:wait(100)
    self:remove_self()
end)
