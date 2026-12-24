-- Script SPORT1 (LEVEL) of the item COMMON in LEVELS.
-- The level SPORT1, the first part of the Uranian space port and of the game.

-- Runs when the level is loaded: fetches the scripts of the space port, which its three levels share.
script("SPORT1", "LEVEL", function(self, s)
    s:load_module_item("DYLAN", "SPORT", 1) -- 1: the item goes away again when nothing uses it
    -- A level never gets left_ground. The trigger only counts as a user of the item, so that it stays with the level.
    self:on_event("stomp", event.left_ground)
end)
