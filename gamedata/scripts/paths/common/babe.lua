-- Script BABE (OBJ) of the item COMMON in PATHS.
-- A babe who waits to be saved: Blasto has only to touch her. She leaves an extra life.
-- From the placement: param_b her animation while she waits, param_c her number (1 to 35, 0 = not counted),
-- script_int_b + 1 the animation when she is saved, script_int_d number of the switch that must be on before she can
-- be saved (0 = none). The scripts CAGE, BABEPLT and S2BABE set these when they make a babe.
script("BABE", "OBJ", function(self, s)
    local stands_on_floor
    self.flags = self.flags | 2 -- is not frozen or burnt to ashes
    if self.param_c ~= 0 then
        if game.get_babe_saved(self.param_c) == 1 then
            self:remove_self_with_respawn(-1)
        end
    end
    s:call(at("setupAI"))
    self.collision_kind = 0
    self.width = 800
    self.collision_mask = 2 -- floors carry her
    self:set_sense_flags(65571) -- 0x10023: sees, notices who is near, turns her head, runs the animation
    self:spawn("bablook")
    if self.script_int_d ~= 0 then
        self:on_event(part.on_shared_value_changed, event.shared_value_changed, 1)
        s:call(part.on_shared_value_changed)
    else
        self.collision_kind = 256 -- can be used
        self:on_event(part.on_used, event.used)
    end
    self:on_event(part.on_message_received, event.message_received, 1)
    self:restart_anim(0)
    s:wait(1)
    s:set_script_name("control")
    -- Stands at her place. When she does not stand on floors (in a cage or carried) she keeps her height, too.
    while true do
        self:set_anim(self.param_b)
        -- 1 / 3924 of the way in a tick; nearer than 3924 units that is at once.
        self.pos_x = game.approach(self.pos_x, self.home_pos_x, 3924)
        self.pos_z = game.approach(self.pos_z, self.home_pos_z, 3924)
        stands_on_floor = self.collision_mask & 2 ~= 0
        s:hold(self.gravity)
        if not stands_on_floor then
            self.pos_y = self.home_pos_y
            self.vel_y = 0
            self.gravity = 0 -- only for this tick
        end
        s:wait(1)
        self.gravity = s:take()
    end
end)

-- A switch may have been thrown; also called once at the start. When hers is on she can be saved.
-- s[-1]: state of the switch.
function part.on_shared_value_changed(self, s)
    local result
    s:reserve(1)
    result, s[-1] = self:get_shared_value("SWITCH", self.script_int_d)
    if result == 0 then
        s[-1] = 0
    end
    result = s[-1]
    if result ~= 0 then
        self.collision_kind = 256
        self:on_event(part.on_used, event.used)
        self:remove_trigger(event.shared_value_changed, part.on_shared_value_changed)
        result = 256
    end
    return s:ret(result)
end

-- Blasto touches her: she is saved. script_short_a: 99 = that happens already.
-- s[-2]: the flare that stays where she was, s[-1]: how many were saved in this level.
function part.on_used(self, s)
    local counted, screen, player, yaw_to_her
    s:reserve(2)
    if self.script_short_a == 99 then
        return
    end
    self.object_a = game.player
    -- Not yet while she hangs in the cage that made her, nor when he is in the air, locked by a scene, or wading,
    -- flying or swimming.
    if self.creator ~= 0 and self.creator == self.parent or (self.object_a.ground_triangle == 0 or game.controls_locked ~= 0 or game.movement_mode ~= 0) then
        self:on_event(part.on_used, event.used)
        return
    end
    self:set_respawn_delay(-1) -- never comes back
    self:raise_event(event.killed)
    self:stop_script("control")
    s:set_script_name("control")
    self.script_short_a = 99
    s:wait(1)
    screen = s:with(game)
    screen:spawn("BABDISP") -- shows the number of saved babes
    screen = s:end_with()
    self:set_sense_flags(16) -- turns
    game.play_babe_voice(2, self.pos_x, self.pos_y, self.pos_z)
    self:set_turn_divisor(8)
    self:turn_to_player()
    game.play_babe_comment(2) -- and he answers
    self:set_sense_flags(131072) -- is not removed when far away
    s:wait(1)
    self.draw_depth_offset = self.object_a.draw_depth_offset
    self.object_a.forward_speed = 0
    self.object_a.move_speed = 0
    player = s:with(self.object_a)
    player:set_anim(0)
    player = s:end_with()
    yaw_to_her = 4095 & self:angle_to(self.object_a.pos_x - self.pos_x, self.object_a.pos_z - self.pos_z)
    player = s:with(self.object_a)
    player:spawn_sibling(part.circle_camera, 90, 4096, yaw_to_her) -- one full turn in three seconds
    player = s:end_with()
    self:set_anim(self.script_int_b + 1)
    s:wait(1)
    self:wait_anim_finished()
    s[-2] = self:create_billboard(5, self.pos_x, self.pos_y - 200, self.pos_z, 0) -- a flare that fades
    self.hidden = 1
    game.set_billboard_color(s[-2], 170, 170, 0)
    game.set_billboard_size(s[-2], 100)
    game.debug_print("setbabearray", self.param_c)
    if self.param_c ~= 0 then
        game.set_babe_saved(self.param_c, 1)
    end
    counted, s[-1] = self:get_shared_value("BABES", 0)
    if counted == 0 then
        self:create_shared_value("BABES", 0, 0)
        s[-1] = s[-1] + 1
        self:set_shared_value("BABES", 0, s[-1])
    else
        s[-1] = s[-1] + 1
        self:set_shared_value("BABES", 0, s[-1])
    end
    self:raise_event(event.script_39) -- tells S2BABE, if that made her
    self:on_event(part.on_model_loaded, event.model_loaded)
    self:request_model("PUEX3", 1) -- the extra life
    s:wait(30)
    self.hidden = 1
    self.collision_kind = 0
end

-- The model of the extra life is there: puts it in her place as soon as she is invisible, and removes her.
function part.on_model_loaded(self, s)
    while self.hidden == 0 do
        s:wait(1)
    end
    self:spawn_actor("PUEX3", "powerup")
    self:remove_self()
end

-- Runs on Blasto: he is filled up, turns to the babe and stands still while the camera goes round him.
-- Arguments: s[-7] ticks, s[-6] angle the camera turns (4096 = once round), s[-5] direction he shall look.
-- s[-4]: angle in a tick, s[-3]: angle of the camera so far, s[-1]: his health, which is kept. s[-2] is not used.
function part.circle_camera(self, s)
    local camera_yaw
    s:reserve(7)
    s[-4] = idiv(s[-6], s[-7])
    s[-3] = 0
    game.controls_locked = 1
    game.refill_player()
    s[-1] = self.health
    while s[-7] > 0 do
        self.health = s[-1]
        self.upper_anim_id = 0
        self.pos_x = self.prev_pos_x
        self.pos_y = self.prev_pos_y
        self.pos_z = self.prev_pos_z
        game.set_player_yaw(game.turn_angle_toward(4095 & self.rot_y, s[-5], 1000))
        camera_yaw = i32(s[-3] + s[-4])
        s[-3] = camera_yaw
        game.set_camera_offsets(150, camera_yaw, 150, 0, -1200)
        s[-7] = s[-7] - 1
        s:wait(1)
    end
    game.reset_camera_offsets()
    game.controls_locked = 0
end

-- Orders from another script: play an animation several times. Takes all messages.
-- s[-3]: kind, 1163284301 = the letters "MOVE": she goes away from her place with it (out of her cage, see CAGEGO).
-- s[-2]: how many times, s[-1]: the animation.
function part.on_message_received(self, s)
    local got_message, waiting_anim, times_left
    s:reserve(3)
    while true do
        got_message, s[-3], s[-2], s[-1] = s:receive_message()
        if got_message == 0 then
            break
        end
        game.debug_print("babe walk")
        if s[-3] == 1163284301 then
            self:pause_script("control") -- or it would hold her at her place
        end
        waiting_anim = self.param_b
        self.param_b = s[-1]
        self:restart_anim(self.param_b)
        s:hold(waiting_anim)
        while true do
            times_left = s[-2]
            s[-2] = s[-2] - 1
            if times_left == 0 then
                break
            end
            self:wait_anim_finished()
            s:wait(1)
            if s[-3] == 1163284301 then
                -- Where she is now is her new place.
                self.home_pos_x = self.pos_x
                self.home_pos_y = self.pos_y
                self.home_pos_z = self.pos_z
            end
        end
        self.param_b = s:take()
        if s[-3] == 1163284301 then
            self:resume_script("control")
        end
    end
end
