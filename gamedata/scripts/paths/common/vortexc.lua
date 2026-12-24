-- Script VORTEXC (OBJ) of the item COMMON in PATHS.
-- The camera while the whirlwind takes Blasto: an unseen actor at the place of the old camera that keeps looking at
-- him. VORTEXO makes it, moves it and removes it.
script("VORTEXC", "OBJ", function(self, s)
    game.debug_print("VORTEXC", " start")
    -- Sense 4194304: turns yaw and pitch to its target.
    self:set_sense_flags(4194304)
    -- Turns slowly at first (1/16 of the way each tick), then faster.
    self:set_turn_divisor(16)
    self:turn_to_player()
    s:wait(2)
    self:set_turn_divisor(8)
    self:take_over_camera()
    s:wait(2)
    game.debug_print("VORTEXC", " end")
end)
