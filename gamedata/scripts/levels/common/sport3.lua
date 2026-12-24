-- Script SPORT3 (LEVEL) of the item COMMON in LEVELS.
-- The level SPORT3, the last part of the space port, with the swamp boss. Besides the scripts of the space port it has
-- the script tTELEP of MATT.

-- Runs when the level is loaded: fetches the scripts of the level.
script("SPORT3", "LEVEL", function(self, s)
    -- 1: the item goes away again when nothing uses it. A level never gets left_ground: the triggers only count as
    -- users of the items, so that they stay with the level.
    s:load_module_item("DYLAN", "SPORT", 1)
    self:on_event("stomp", event.left_ground)
    s:load_module_item("MATT", "SPORT3", 1)
    self:on_event("tTELEP", event.left_ground)
end)
