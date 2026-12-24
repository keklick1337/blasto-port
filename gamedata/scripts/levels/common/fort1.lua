-- Script FORT1 (LEVEL) of the item COMMON in LEVELS.
-- The level FORT1, the hall in the middle of Bosc's fortress, with the doors to other levels and Evil Blasto. Whoever
-- comes with a jetpack loses it here.

-- Runs when the level is loaded: fetches the scripts of the level and takes the jetpack away.
script("FORT1", "LEVEL", function(self, s)
    local _
    s:load_module_item("MATT", "FORT1", 1) -- 1: the item goes away again when nothing uses it
    -- A level never gets left_ground. The trigger only counts as a user of the item, so that it stays with the level.
    self:on_event("HUBDOOR", event.left_ground)
    s:load_module_item("PATHS", "LOSEJP", 1)
    self.object_a = game.player
    local player = s:with(self.object_a)
    player:spawn("losejp")
    _ = s:end_with()
end)
