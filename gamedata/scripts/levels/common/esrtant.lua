-- Script ESRTANT (LEVEL) of the item COMMON in LEVELS.
-- The level DESRTANT, the caves of the ants (the script of a level with eight letters lacks the first). MATT has its
-- steam and rocks, PATHS the wizard of the ants.

-- Runs when the level is loaded: fetches the scripts of the level.
script("ESRTANT", "LEVEL", function(self, s)
    -- 1: the item goes away again when nothing uses it. A level never gets left_ground: the triggers only count as
    -- users of the items, so that they stay with the level.
    s:load_module_item("MATT", "DESERTA", 1)
    self:on_event("stmrock", event.left_ground)
    s:load_module_item("PATHS", "DESERTA", 1)
    self:on_event("ANTWIZM", event.left_ground)
end)
