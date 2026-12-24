-- Script FORT7 (LEVEL) of the item COMMON in LEVELS.
-- The level FORT7, a part of Bosc's fortress. It shares its scripts with FORT8, there is no item FORT7.

-- Runs when the level is loaded: fetches the scripts of the level.
script("FORT7", "LEVEL", function(self, s)
    s:load_module_item("MATT", "FORT8", 1) -- 1: the item goes away again when nothing uses it
    -- A level never gets left_ground. The trigger only counts as a user of the item, so that it stays with the level.
    self:on_event("SURF", event.left_ground)
end)
