-- Script THRONE (OBJ) of the item FORT5 in MATT.
-- Bosc's throne and the scene before the last fight: when the player comes near he is stopped, Bosc rises on his throne
-- out of the floor and speaks, and goes down again. Then BROBOT brings up the robot.
--   object_a        Bosc
--   object_b        the player; for a moment the camera of the scene, at the end the platform BROBOT
--   object_c        a hidden robot, which only keeps the models in memory
--   script_short_a  ticks of the movement that is under way
script("THRONE", "OBJ", function(self, s)
    self:replace_sense_flags(131072)
    self:on_event(part.on_cutscene_cue, event.cutscene_cue, 1)
    self.no_object_collision = 1
    -- It waits 3000 below its place.
    self.pos_y = self.pos_y + 3000
    self.hidden = 1
    -- The three models of the fight are loaded one after the other, Bosc last.
    self:on_event(part.on_body_loaded, event.model_loaded)
    self:request_model("ROBOTB", 0)
    self:spawn(part.monitor)
end)

-- Stops the player as soon as he is within 6200, also when the models are not there yet.
function part.monitor(self, s)
    s:set_script_name("monitor")
    s:wait(10)
    while 38440000 < self.player_distance_squared do
        s:wait(3)
    end
    local kept_object = self.object_a
    self.object_a = game.player
    self.object_a.vel_x = 0
    self.object_a.vel_y = 0
    self.object_a.vel_z = 0
    self.object_a.forward_speed = 0
    self.object_a.move_speed = 0
    self.object_a = kept_object
    game.controls_locked = 1
end

-- The robot's body; 2036427631 is the name "okay" of the attachment.
function part.on_body_loaded(self, s)
    self.object_c = self:spawn_attached_actor("ROBOTB", "hideIt", 2036427631)
    self:on_event(part.on_legs_loaded, event.model_loaded)
    self:request_model("ROBOTA", 0)
end

-- The robot's legs; 1869508462 is the name "nono".
function part.on_legs_loaded(self, s)
    local hidden_robot = s:with(self.object_c)
    hidden_robot:spawn_attached_actor("ROBOTA", "hideIt", 1869508462)
    local _ = s:end_with()
    self:on_event(part.play_scene, event.model_loaded)
    self:request_model("BOSC", 0)
end

-- The scene. s[-3]: number of the cut scene, 1 for a player with the reward "naked Blasto", else 0; s[-2]: ticks it
-- still waits; s[-1]: the player as the camera of the scene knows him, 0 while it is not ready.
function part.play_scene(self, s)
    local ticks_left, player, bosc, _
    s:reserve(3)
    if game.blasto_nude == 0 then
        s[-3] = 0
    else
        s[-3] = 1
    end
    self.object_a = self:spawn_actor("BOSC", "BOSC")
    self.object_a.hidden = 1
    _, self.vector_a_x, self.vector_a_y, self.vector_a_z = self:get_mark_of_model(1)
    self.object_a.pos_x = self.vector_a_x
    self.object_a.pos_y = self.vector_a_y + 3000
    self.object_a.pos_z = self.vector_a_z
    -- 2048: half a turn, he looks at the player.
    self.object_a.rot_y = 2048
    self.script_short_a = 120
    self:stop_script("monitor")
    -- Until the player is within 6500.
    while 42250000 < self.player_distance_squared do
        s:wait(5)
    end
    self.object_a.hidden = 0
    self.hidden = 0
    s:take_signal()
    -- Place 1 of a cut scene is Bosc.
    game.set_cutscene_actor(1, self.object_a)
    self.object_b = game.player
    game.debug_print_value("disable_pad", self.object_b.anim_id)
    game.controls_locked = 1
    player = s:with(self.object_b)
    player:set_anim(0)
    _ = s:end_with()
    self.object_b.move_speed = 0
    self.object_b.rot_z = 0
    s:wait(1)
    -- Waits up to 20 seconds for the camera of the scene (SCRCAMM, an actor with a model CAMERA...). It is ready when
    -- it has the player in its object_b. Its bit 4: it stays for another scene.
    s[-2] = 600
    s[-1] = 0
    while true do
        s[-2] = s[-2] - 1
        if s[-1] ~= 0 or s[-2] == 0 then
            break
        end
        local kept_player = self.object_b
        local scene_camera = game.find_actor_by_model_prefix("CAMERA", 6)
        self.object_b = scene_camera
        s:hold(kept_player)
        if scene_camera ~= 0 then
            self.object_b.script_int_d = self.object_b.script_int_d | 4
            self.object_b = self.object_b.object_b
        end
        s[-1] = self.object_b
        self.object_b = s:take()
        s:wait(1)
    end
    self.object_b.rot_z = 0
    if s[-2] > 0 then
        -- Loads Blasto's animations for the scene; scrplay signals when they are there.
        s:take_signal()
        local cutscene = s[-3]
        player = s:with(self.object_b)
        player:spawn_child("scrplay", cutscene)
        _ = s:end_with()
        s:wait_signal()
        self.object_b = game.player
        player = s:with(self.object_b)
        player:restart_anim(1)
        _ = s:end_with()
        -- Cue for the camera (kind 5) with action 6: brings Blasto to his place. He stands there when his animation is
        -- 0 again, which may take 8 seconds.
        self:raise_event(event.cutscene_cue, 5, 6)
        s[-2] = 240
        while true do
            s[-2] = s[-2] - 1
            if self.object_b.anim_id == 0 or s[-2] == 0 then
                break
            end
            s:wait(1)
        end
        if s[-2] > 0 then
            -- Throne and Bosc rise by 25 per tick, 3000 in all.
            self:start_loop_sound("enrb", 10, 2112)
            while true do
                ticks_left = self.script_short_a
                self.script_short_a = self.script_short_a - 1
                if ticks_left == 0 then
                    break
                end
                -- The voices begin 40 ticks before the top. From then on the cues move everything (scranim).
                if self.script_short_a == 40 then
                    if game.play_cutscene(s[-3]) ~= 0 then
                        bosc = s:with(self.object_a)
                        bosc:spawn("scranim", 1)
                        _ = s:end_with()
                    else
                        -- It cannot be played: ends the scene for Blasto (kind 0) and the camera (kind 5).
                        self:raise_event(event.cutscene_cue, 0, 65535)
                        self:raise_event(event.cutscene_cue, 5, 65535)
                    end
                end
                self.pos_y = self.pos_y - 25
                self.object_a.pos_y = self.object_a.pos_y - 25
                s:wait(1)
            end
            self:stop_loop_sound(2112)
            -- Ends the script BOSC.
            bosc = s:with(self.object_a)
            bosc:signal_script("bosc")
            _ = s:end_with()
            return
        end
    end
    -- Something did not get ready in time: throne and Bosc come up without a word and go down at once, and the fight
    -- begins.
    game.controls_locked = 0
    self:start_loop_sound("enrb", 10, 2112)
    while true do
        ticks_left = self.script_short_a
        self.script_short_a = self.script_short_a - 1
        if ticks_left == 0 then
            break
        end
        self.pos_y = self.pos_y - 25
        self.object_a.pos_y = self.object_a.pos_y - 25
        s:wait(1)
    end
    self:stop_loop_sound(2112)
    bosc = s:with(self.object_a)
    bosc:signal_script("bosc")
    _ = s:end_with()
    s:push(3, 0)
    s:call(part.on_cutscene_cue, 2)
end

-- A cue of the scene. s[-2]: its kind, s[-1]: its value. Kind 3, near the end: throne and Bosc go down by 100 per tick,
-- and BROBOT (the actor with the model BBOD) gets the 16 waypoints of the throne and begins.
function part.on_cutscene_cue(self, s)
    local result, ticks_left, platform, _
    s:reserve(2)
    result = b2i(s[-2] == 3)
    if result ~= 0 then
        self.script_short_a = 30
        self:start_loop_sound("enrb", 10, 2112)
        while true do
            ticks_left = self.script_short_a
            self.script_short_a = self.script_short_a - 1
            if ticks_left == 0 then
                break
            end
            self.pos_y = self.pos_y + 100
            self.object_a.pos_y = self.object_a.pos_y + 100
            s:wait(1)
        end
        self:stop_loop_sound(2112)
        local found_platform = game.find_actor_by_model("BBOD")
        self.object_b = found_platform
        if found_platform ~= 0 then
            -- script_short_a counts the waypoints here.
            self.script_short_a = 0
            while self.script_short_a < 16 do
                local step = self.script_short_a
                local waypoint = self:get_waypoint_id_of(self.script_short_a)
                platform = s:with(self.object_b)
                platform:set_waypoint_id(step, waypoint)
                _ = s:end_with()
                self.script_short_a = self.script_short_a + 1
            end
            platform = s:with(self.object_b)
            platform:raise_event(30)
            _ = s:end_with()
        end
        self.hidden = 1
        local hidden_robot = s:with(self.object_c)
        hidden_robot:remove_self()
        _ = s:end_with()
        result = 1
    end
    return s:ret(result)
end
