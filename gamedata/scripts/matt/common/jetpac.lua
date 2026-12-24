-- Script jetpac (OBJ) of the item COMMON in MATT.
-- Gives the player a new jetpack in place of the one he may have. Started by its pickup.
script("jetpac", "OBJ", function(self, s)
    local _
    if self.jetpack ~= 0 then
        local old_jetpack = s:with(self.jetpack)
        old_jetpack:remove_self()
        _ = s:end_with()
    end
    self.jetpack = 0
    self.jetpack_bone = 0
    -- The script "jetpack" puts it onto his back. 1128353866 are the letters "JPAC", without effect.
    self:spawn_attached_actor("JETPACK", "jetpack", 1128353866)
end)
