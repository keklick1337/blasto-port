-- Script CANSTRT (OBJ) of the item COMMON in PATHS.
-- Starts a cut scene. It runs on one of its actors: spawn_sibling(at("CANSTRT"), cut scene, actor's number, cue).
-- Blasto is stopped, the scene's camera (a script SCRCAM on a model CAMERA...) is waited for, then the recording
-- starts, and its cues drive camera and actors (SCRCAMM, scrplay on Blasto, scranim on this actor).
-- Arguments: s[-6] number of the cut scene, s[-5] number of this actor in it, s[-4] which first cue the camera gets.
-- s[-3]: what the camera is about, 0 = no camera yet. s[-2]: countdown for each wait. s[-1]: 1 = the scene runs.
script("CANSTRT", "OBJ", function(self, s)
    local result, player, this_actor, saved_object_b, cutscene
    s:reserve(6)
    s[-1] = 0
    -- object_b is the player from here on; it also tells that this script ran already.
    if self.object_b == game.player then
        return
    end
    this_actor = self:get_self()
    game.set_cutscene_actor(s[-5], this_actor)
    self.object_b = game.player
    game.debug_print_value("disable_pad", self.object_b.anim_id)
    game.controls_locked = 1
    self.object_b.flags = self.object_b.flags | 32768 -- the guns of the enemies fail during the scene
    player = s:with(self.object_b)
    player:set_anim(0)
    player = s:end_with()
    self.object_b.move_speed = 0
    self.object_b.rot_z = 0
    s:wait(1)
    game.debug_print("disable_pad", self.object_b.anim_id)
    -- Waits up to 600 ticks for the camera of the scene: its object_b is set (to the player) when it is ready.
    s[-2] = 600
    s[-3] = 0
    while true do
        s[-2] = s[-2] - 1
        if s[-3] ~= 0 or s[-2] == 0 then
            break
        end
        saved_object_b = self.object_b
        result = game.find_actor_by_model_prefix("CAMERA", 6)
        self.object_b = result
        s:hold(saved_object_b)
        if result ~= 0 then
            self.object_b = self.object_b.object_b
        end
        s[-3] = self.object_b
        self.object_b = s:take()
        s:wait(1)
    end
    self.object_b.rot_z = 0
    if s[-2] > 0 then
        game.debug_print("SCRIPT CAM ", 59 - s[-2])
        -- Loads Blasto's animations for this scene and waits until scrplay says that it is done.
        s:take_signal()
        cutscene = s[-6]
        player = s:with(self.object_b)
        player:spawn_child("scrplay", cutscene)
        player = s:end_with()
        game.debug_print("sync S")
        s:wait_signal()
        game.debug_print("sync E")
        self.object_b = game.player
        player = s:with(self.object_b)
        player:restart_anim(0)
        player = s:end_with()
        player = s:with(self.object_b)
        player:restart_anim(1)
        player = s:end_with()
        -- A first cue for the camera (actor 5), see SCRCAMM: Blasto walks to mark 0 of its model and turns to mark 1.
        -- With action 6 he is also put exactly on mark 0, with action 20 he stops near it.
        if s[-4] == 0 then
            self:raise_event(event.cutscene_cue, 5, 20)
        else
            self:raise_event(event.cutscene_cue, 5, 6)
        end
        -- Waits up to 240 ticks until he has arrived.
        s[-2] = 240
        while true do
            s[-2] = s[-2] - 1
            if self.object_b.anim_id == 0 or s[-2] == 0 then
                break
            end
            s:wait(1)
        end
        -- Starts the recording: tries every 10 ticks, for 180 ticks.
        if s[-2] > 0 then
            s[-2] = 180
            while true do
                result = game.play_cutscene(s[-6])
                s[-1] = result
                if result ~= 0 or s[-2] <= 0 then
                    break
                end
                s[-2] = s[-2] - 10
                s:wait(10)
            end
        end
    else
        game.debug_print("NO SCRIPT CAM")
    end
    if s[-1] ~= 0 then
        self:spawn("scranim", s[-5])
    else
        -- It did not work: gives Blasto back and tells his script (0) and the camera (5) that the scene is over.
        game.controls_locked = 0
        self.object_b.flags = self.object_b.flags & -32769
        self:raise_event(event.cutscene_cue, 0, 65535)
        self:raise_event(event.cutscene_cue, 5, 65535)
    end
    player = s:with(self.object_b)
    player:restart_anim(0)
    player = s:end_with()
end)
