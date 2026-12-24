-- Script CITY1 (LEVEL) of the item COMMON in LEVELS.
-- The level CITY1, Alienville. Its scripts are the item CITY1 of the module MATT: fans, mines, saucers, the flying eye
-- and others.

-- Runs when the level is loaded: fetches the scripts of the level.
script("CITY1", "LEVEL", function(self, s)
    s:load_module_item("MATT", "CITY1", 1) -- 1: the item goes away again when nothing uses it
    -- A level never gets left_ground. The trigger only counts as a user of the item, so that it stays with the level.
    self:on_event("SAUCER", event.left_ground)
end)
