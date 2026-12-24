-- Script hide (OBJ) of the item COMMON in PATHS.
-- Makes an actor invisible: one that is only there to keep its model loaded (see BABEDOR).
script("hide", "OBJ", function(self, s)
    game.debug_print("hide obj")
    self.hidden = 1
end)
