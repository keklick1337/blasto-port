-- Script FORT8 (LEVEL) of the item COMMON in LEVELS.
-- The level FORT8, a part of Bosc's fortress. The only script of its item in MATT is SURF.

-- Runs when the level is loaded: fetches the scripts of the level.
script("FORT8", "LEVEL", function(self, s)
    s:load_module_item("MATT", "FORT8", 1) -- 1: the item goes away again when nothing uses it
    -- A level never gets left_ground. The trigger only counts as a user of the item, so that it stays with the level.
    self:on_event("SURF", event.left_ground)
end)
