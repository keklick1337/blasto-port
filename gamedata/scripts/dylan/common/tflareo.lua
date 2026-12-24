-- Script TFLAREO (TAGGED) of the item COMMON in DYLAN.
-- An orange light that stands still.
script("TFLAREO", "TAGGED", function(self, s)
    -- TFLAREW makes the light in the middle of the marked part; only the colour differs.
    s:call(at("TFLAREW", "make_light"))
    game.set_billboard_color(self.billboards, 190, 100, 30)
end)
