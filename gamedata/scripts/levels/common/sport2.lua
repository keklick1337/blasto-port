-- Script SPORT2 (LEVEL) of the item COMMON in LEVELS.
-- The level SPORT2, the second part of the space port. Besides the scripts of the space port it has the robot policeman
-- (BUZZ), and bFrozen (MATT): Blasto frozen by the policeman's ice grenade.

-- Runs when the level is loaded: fetches the scripts of the level.
script("SPORT2", "LEVEL", function(self, s)
    -- 1: the item goes away again when nothing uses it. A level never gets left_ground: the triggers only count as
    -- users of the items, so that they stay with the level.
    s:load_module_item("MATT", "SPORT2", 1)
    self:on_event("bFrozen", event.left_ground)
    s:load_module_item("BUZZ", "SPORT2", 1)
    self:on_event("COP", event.left_ground)
    s:load_module_item("DYLAN", "SPORT", 1)
    self:on_event("stomp", event.left_ground)
end)
