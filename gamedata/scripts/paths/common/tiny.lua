-- Script TINY (OBJ) of the item COMMON in PATHS.
-- One of the giants of CITY1 and FORT8. Only a stub: the script that does the work, TINYM, is loaded when a level with
-- a giant needs it, and he is not seen before.
script("TINY", "OBJ", function(self, s)
    game.debug_print("0ay", self.rot_y)
    self.hidden = 1
    -- Sense 16: turning only; he keeps the direction of the placement.
    self:replace_sense_flags(16)
    self:turn_to_yaw(self.rot_y)
    s:load_module_item("PATHS", "TINYM", 1)
    self.hidden = 0
    self:spawn("TINYM")
end)
