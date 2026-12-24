-- Script TFLAREP (TAGGED) of the item COMMON in DYLAN.
-- A purple light that stands still. No level of the disc has one.
script("TFLAREP", "TAGGED", function(self, s)
    -- TFLAREW makes the light in the middle of the marked part; only the colour differs.
    s:call(at("TFLAREW", "make_light"))
    game.set_billboard_color(self.billboards, 190, 30, 190)
end)
