-- Script CITY2 (LEVEL) of the item COMMON in LEVELS.
-- For a level CITY2 that the finished game does not have: no level of the disc has this name. Its scripts, the item
-- CITY2 of the module MATT, are saucers and time bombs.

-- Would run when the level is loaded: fetches the scripts of the level.
script("CITY2", "LEVEL", function(self, s)
    s:load_module_item("MATT", "CITY2", 1) -- 1: the item goes away again when nothing uses it
    -- A level never gets left_ground. The trigger only counts as a user of the item, so that it stays with the level.
    self:on_event("tymbomb", event.left_ground)
end)
