-- Script SCRCAM (OBJ) of the item COMMON in PATHS.
-- The camera of a cut scene, an unseen actor of the level. Only a stub: the script that does the work, SCRCAMM, is
-- loaded when a level with such a camera needs it.
script("SCRCAM", "OBJ", function(self, s)
    game.debug_print("scrcam stub")
    self.hidden = 1
    s:load_module_item("PATHS", "SCRCAMM", 1)
    self:spawn("SCRCAMM")
    game.debug_print("scrcam stub", " done")
end)
