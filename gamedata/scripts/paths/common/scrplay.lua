-- Script scrplay (OBJ) of the item COMMON in PATHS.
-- Gets the player ready for a cut scene: takes the controls away, loads his animations for it (set 4) and lets scranim
-- play them. CANSTRT and the throne of FORT5 start it on the player with spawn_child and wait for its signal.
script("scrplay", "OBJ", function(self, s)
    -- s[-2]: number of the cut scene, also of the set of animations. s[-1]: not used.
    s:reserve(2)
    game.controls_locked = 1
    s:push(4, s[-2], 0)
    s:call(at("playovr"), 3)
    local load_result = s.result
    if load_result ~= 1 then
        s:call(part.play_without_anims)
        s:signal_parent_script()
        return
    end
    game.debug_print("SCRIPT ", "START")
    self:set_anim(0)
    self:on_event(part.end_scene, event.script_33)
    self.look_bone = 0
    self.torso_bone = 0
    -- 0: the player's place in the scene.
    self:spawn("scranim", 0)
    s:signal_parent_script()
end)

-- The scene is over (raised by scranim, or by the camera): basic animations and the controls are back.
function part.end_scene(self, s)
    game.unlock_player_anim_set(4)
    s:push(0, 0, 0)
    s:call(at("playovr"), 3)
    self:restart_anim(0)
    game.controls_locked = 0
    -- Flag 32768, set by CANSTRT: the shots of enemies go wrong during the scene.
    self.flags = self.flags & -32769
    game.debug_print("BLASTO ", "SCRIPT ", "DONE")
end

-- The set could not be loaded: he stands in his basic animation until the scene is over.
function part.play_without_anims(self, s)
    s:push(0, 0, 0)
    s:call(at("playovr"), 3)
    self:restart_anim(0)
    game.controls_locked = 1
    game.debug_print("BLASTO ", "SCRIPT ", "ERROR! ", "WAITING")
    self:on_event(part.on_cutscene_cue, event.cutscene_cue, 1)
    return s:ret(1)
end

-- Only without his animations: waits for the last cue. s[-2]: the place it is for, s[-1]: 65535 = the end.
function part.on_cutscene_cue(self, s)
    s:reserve(2)
    if s[-2] == 0 and s[-1] == 65535 then
        self:remove_trigger(event.cutscene_cue, part.on_cutscene_cue)
        game.controls_locked = 0
    end
end
