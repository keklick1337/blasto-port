-- Script P3TOSWP (LEVEL) of the item COMMON in LEVELS.
-- The passage SP3TOSWP behind SPORT3, where the capsule to the desert stands (the script of a level with eight letters
-- lacks the first). It uses the scripts of the space port.

-- Runs when the level is loaded: fetches the scripts of the space port.
script("P3TOSWP", "LEVEL", function(self, s)
    s:load_module_item("DYLAN", "SPORT", 1) -- 1: the item goes away again when nothing uses it
    -- A level never gets left_ground. The trigger only counts as a user of the item, so that it stays with the level.
    self:on_event("stomp", event.left_ground)
end)
