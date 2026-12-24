-- Script ESRTSWM (LEVEL) of the item COMMON in LEVELS.
-- The level DESRTSWM, the part of the desert under water (the script of a level with eight letters lacks the first).
-- Its only script of its own is the floating mine.

-- Runs when the level is loaded: fetches the scripts of the level.
script("ESRTSWM", "LEVEL", function(self, s)
    s:load_module_item("MATT", "DESERTS", 1) -- 1: the item goes away again when nothing uses it
    -- A level never gets left_ground. The trigger only counts as a user of the item, so that it stays with the level.
    self:on_event("FLTMINE", event.left_ground)
end)
