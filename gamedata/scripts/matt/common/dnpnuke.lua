-- Script dnpnuke (GLOBAL) of the item COMMON in MATT.
-- The bonus switch that is a trap (the name probably means "do not press"). A nuke goes off where the player stands
-- and burns him to ashes.
script("dnpnuke", "GLOBAL", function(self, s)
    local _
    s:wait(7)
    -- Billboard 17: the flash of the nuke, which nukefx lets grow.
    self:spawn("nukefx", self:create_billboard(17, self.player.pos_x, self.player.pos_y, self.player.pos_z, 0))
    local player = s:with(self.player)
    -- 2019978593 are the letters "amfx", the bank of the general effects.
    player:play_sound(2019978593, 5)
    _ = s:end_with()
    player = s:with(self.player)
    player:spawn("blashto")
    _ = s:end_with()
end)
