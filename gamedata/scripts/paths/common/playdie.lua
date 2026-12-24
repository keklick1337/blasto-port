-- Script PLAYDIE (OBJ) of the item COMMON in PATHS.
-- An enemy that plays one animation, number param_c, and is gone for good. No level uses it.
script("PLAYDIE", "OBJ", function(self, s)
    s:call(at("setupAI"))
    self:set_anim(self.param_c)
    self:wait_anim_finished()
    self:set_respawn_delay(-1)
    self:remove_self()
    -- It is being removed already; PEAR has nothing left to do here.
    return s:jump(at("PEAR"))
end)
