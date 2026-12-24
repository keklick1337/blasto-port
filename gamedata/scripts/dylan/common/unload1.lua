-- Script unload1 (GLOBAL) of the item COMMON in DYLAN.
-- Frees the module CHARDEF. Its only script starts this at its end, when the tables of the characters are set up.
script("unload1", "GLOBAL", function(self, s)
    game.unload_module("CHARDEF")
end)
