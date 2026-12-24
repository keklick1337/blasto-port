-- Script TFLAREG (TAGGED) of the item COMMON in DYLAN.
-- A green light that stands still.
script("TFLAREG", "TAGGED", function(self, s)
    -- TFLAREW makes the light in the middle of the marked part; only the colour differs.
    s:call(at("TFLAREW", "make_light"))
    game.set_billboard_color(self.billboards, 30, 190, 30)
end)
