-- Script SPIRE1 (LEVEL) of the item COMMON in LEVELS.
-- The level SPIRE1, the way up between Alienville and the fortress. BUZZ has its robot policeman, MATT its rocks,
-- seesaws, saucers and time bombs.

-- Runs when the level is loaded: fetches the scripts of the level.
script("SPIRE1", "LEVEL", function(self, s)
    -- 1: the item goes away again when nothing uses it. A level never gets left_ground: the triggers only count as
    -- users of the items, so that they stay with the level.
    s:load_module_item("BUZZ", "SPIRE1", 1)
    self:on_event("COP", event.left_ground)
    s:load_module_item("MATT", "SPIRE1", 1)
    self:on_event("SEESAW", event.left_ground)
end)
