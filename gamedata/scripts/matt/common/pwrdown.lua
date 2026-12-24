-- Script pwrdown (OBJ) of the item COMMON in MATT.
-- On the player: ends all his special states (invisible, god mode, big head). Started when he loses his special weapon
-- and at the beginning of a new game.
script("pwrdown", "OBJ", function(self, s)
    -- Invisible and god mode end by themselves when they are signalled.
    self:signal_script("casper")
    self:signal_script("godmode")
    -- The big head; its bone gets its size back below.
    self:stop_script("pumpHed")
    -- Ends the script that lets him run out of air.
    self:spawn("surface")
    if self.gun ~= 0 then
        self.gun.hidden = 0
    end
    self.bone_scale_y = 4096
    self.bone_scale_z = 4096
    self.bone_scale_x = 4096
    self.scaled_bone = 0
    self.hidden = 0
    -- Cheat "small player": a quarter of the size.
    if game.test_cheat_flags(1) ~= 0 then
        self.scale_x = 1024
        self.scale_y = 1024
        self.scale_z = 1024
    end
    -- Clears 0x2000 (comes back from death) and 0x8000 (guns of enemies fail near him).
    self.flags = self.flags & -40961
    -- 2: the colour of a power-up is taken off.
    self:set_vertex_tint(2, 0, 100, 100, 100, 240)
end)
