-- Script vortex (GLOBAL) of the item COMMON in MATT.
-- The whirl over the screen when the player goes through a vortex. Loads the item with the script Vortex and starts
-- that, which differs from this one only by its large V. s[-1]: how many frames the whirl lasts.
script("vortex", "GLOBAL", function(self, s)
    s:reserve(1)
    s:load_module_item("", "Vortex", 1)
    self:spawn("Vortex", s[-1])
end)
