-- Script BOSC (OBJ) of the item FORT5 in MATT.
-- Bosc on his throne in the scene before the last fight. THRONE moves him and starts his animations; this script only
-- prepares him.
script("BOSC", "OBJ", function(self, s)
    s:set_script_name("bosc")
    -- 4096 keeps the whole speed, 512 an eighth of it per tick.
    self.drag_x = 512
    self.drag_y = 4096
    self.drag_z = 512
    self.gravity = 0
    self.move_speed = 256
    -- 0x30000: his animation runs, and he stays when the player is far away.
    self:replace_sense_flags(196608)
    -- Ends when THRONE signals "bosc": the throne has come up. Nothing follows.
    repeat
        s:wait(1)
    until s:take_signal() ~= 0
end)
