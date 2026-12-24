-- Script jpshoot (OBJ) of the item COMMON in PATHS.
-- By its name a shot from the earlier jetpack (see jpack): plays animation 12, firing, once. No script starts it.
script("jpshoot", "OBJ", function(self, s)
    self:wait_anim_started()
    self:restart_anim(12)
    self:wait_anim_finished()
    game.no_operation_109(1) -- does nothing
end)
