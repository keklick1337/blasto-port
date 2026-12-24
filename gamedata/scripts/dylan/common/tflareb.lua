-- Script TFLAREB (TAGGED) of the item COMMON in DYLAN.
-- A blue light that stands still.
script("TFLAREB", "TAGGED", function(self, s)
    -- TFLAREW makes the light in the middle of the marked part; only the colour differs.
    s:call(at("TFLAREW", "make_light"))
    game.set_billboard_color(self.billboards, 30, 30, 190)
end)
