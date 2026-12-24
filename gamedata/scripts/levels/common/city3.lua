-- Script CITY3 (LEVEL) of the item COMMON in LEVELS.
-- The level CITY3, the sewer. Its only script of its own is the floating mine.

-- Runs when the level is loaded: sets how high one can see and fetches the scripts of the level.
script("CITY3", "LEVEL", function(self, s)
    self.script_int_a = 13000 -- of a level: how far up and down it is drawn
    s:load_module_item("MATT", "SEWER", 1) -- 1: the item goes away again when nothing uses it
    -- A level never gets left_ground. The trigger only counts as a user of the item, so that it stays with the level.
    self:on_event("FLTMINE", event.left_ground)
end)
