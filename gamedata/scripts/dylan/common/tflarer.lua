-- Script TFLARER (TAGGED) of the item COMMON in DYLAN.
-- A light that stands still. By its name it should be red, but it is as white as that of TFLAREW.
script("TFLARER", "TAGGED", function(self, s)
    -- TFLAREW makes the light in the middle of the marked part; only the colour differs.
    s:call(at("TFLAREW", "make_light"))
    game.set_billboard_color(self.billboards, 130, 130, 130)
end)
