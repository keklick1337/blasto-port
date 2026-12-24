-- Script scranim (OBJ) of the item COMMON in PATHS.
-- Makes an actor play its part in a cut scene: the cues of the running scene say which animation comes next.
script("scranim", "OBJ", function(self, s)
    -- s[-1]: place of this actor in the scene, 0 = the player, 1 = Bosc.
    s:reserve(1)
    game.debug_print("SPLAY ", "START!", s[-1])
    local this_actor = self:get_self()
    game.set_cutscene_actor(s[-1], this_actor)
    -- script_int_c: the same number, for the cues.
    self.script_int_c = s[-1]
    self:on_event(part.on_cutscene_cue, event.cutscene_cue, 1)
end)

-- A cue. s[-2]: for which place, s[-1]: an animation of the set in use; negative = play it once, 65535 = the end.
function part.on_cutscene_cue(self, s)
    s:reserve(2)
    -- A new cue ends the one that still waits for its animation, whoever it was for.
    self:stop_script("SCplay")
    s:set_script_name("SCplay")
    if s[-2] == self.script_int_c then
        if s[-1] < 0 then
            -- Once to the end, then animation 0.
            self:restart_anim(-s[-1], 1)
            local anim_number = i32(-s[-1] + 1)
            local frame = sar(self.anim_next_frame, 8)
            local this_actor = self:get_self()
            game.debug_print("SPLAY ", s[-2], "NLoop", anim_number, frame, this_actor)
            self:wait_anim_finished()
            self:restart_anim(0)
        elseif s[-1] ~= 65535 then
            -- Again and again, until the next cue.
            self:restart_anim(s[-1], 0)
            local anim_number = i32(s[-1] + 1)
            local frame = sar(self.anim_next_frame, 8)
            local this_actor = self:get_self()
            game.debug_print("SPLAY ", s[-2], "Loop", anim_number, frame, this_actor)
        else
            -- The scene is over for this actor; script_33 lets the player's script (scrplay) clean up.
            self:remove_trigger(event.cutscene_cue, part.on_cutscene_cue)
            self:restart_anim(0)
            self:raise_event(event.script_33)
            local this_actor = self:get_self()
            game.debug_print("SPLAY ", s[-2], "DONE!", this_actor)
        end
    end
end
