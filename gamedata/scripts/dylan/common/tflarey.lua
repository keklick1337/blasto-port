-- Script TFLAREY (TAGGED) of the item COMMON in DYLAN.
-- A yellow light that stands still.
script("TFLAREY", "TAGGED", function(self, s)
    -- TFLAREW makes the light in the middle of the marked part; only the colour differs.
    s:call(at("TFLAREW", "make_light"))
    game.set_billboard_color(self.billboards, 190, 190, 30)
end)
