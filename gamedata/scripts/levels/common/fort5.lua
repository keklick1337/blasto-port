-- Script FORT5 (LEVEL) of the item COMMON in LEVELS.
-- The level FORT5, Bosc's throne room with the last fight against his robots.

-- Runs when the level is loaded: takes a weapon away, sets how high one can see and fetches the scripts of the level.
script("FORT5", "LEVEL", function(self, s)
    game.remove_special_weapon(5) -- the Xenomatic
    self.script_int_a = 15000 -- of a level: how far up and down it is drawn
    s:load_module_item("MATT", "FORT5", 1) -- 1: the item goes away again when nothing uses it
    -- A level never gets left_ground. The trigger only counts as a user of the item, so that it stays with the level.
    self:on_event("ROBOTB", event.left_ground)
end)
