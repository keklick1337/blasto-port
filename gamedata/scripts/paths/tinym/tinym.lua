-- Script TINYM (OBJ) of the item TINYM in PATHS.
-- Tiny, the giant (item TINY): two of them, in CITY1 and in FORT8. He runs after the PEAR creatures and after Blasto
-- and eats whom he touches. Only the mega blast kills him; pistol shots bounce off.
-- script_short_a: what he does, 1 idle (DoIdle), 2 chases, 3 eats, 5 goes home.
-- object_a: whom he eats. object_b: the figure of a PEAR while he eats it. object_c: whom he runs after.
script("TINYM", "OBJ", function(self, s)
    self:hold_texture("TINY")
    s:call(at("setupAI"))
    self.draw_depth_offset = 600
    self.health = 13320
    -- 2: he cannot be frozen or burned to ashes.
    self:set_actor_flags(2 | self:get_actor_flags())
    self.collision_mask = 7
    -- 0x850019: sees the player (1), floor below (8), turns to his target (0x10), runs his animation (0x10000), is kept
    -- on land (0x40000), minds other enemies too (0x800000).
    self:replace_sense_flags(8716313)
    self.object_c = game.player
    -- Loads how Blasto dies when he is eaten: set 13 is dying, number 2 of it.
    local player = s:with(self.object_c)
    game.select_player_anim_set(13, 2)
    player = s:end_with()
    self.width = 600
    self.height = 1400
    s:wait(30)
    self:on_event(part.on_touched, event.used)
    self:on_event(part.on_hit_or_killed, event.killed)
    self:on_event(part.on_hit_or_killed, event.hit)
    self:on_event(part.chase, event.player_near, 1)
    self:on_event(part.chase, event.sees_player, 1)
    self:on_event(at("hear"), event.message_received, 1)
    self:spawn_sibling(at("DoIdle"))
end)

-- Hit, or his health is gone, s[-2]: by whom. All but the mega blast only fills his health up again and sets the two
-- triggers anew. s[-1]: pitch of the sound of a shot that bounces off.
function part.on_hit_or_killed(self, s)
    s:reserve(2)
    local kept_object = self.object_c
    self.object_c = s[-2]
    -- 0x1004: a shot of the player. While he eats nothing hurts him.
    local does_not_count = self.object_c.collision_kind & 4100 == 0 or self.script_short_a == 3
    s:hold(kept_object)
    if does_not_count then
        self.health = 13320
        self:remove_trigger(event.killed, part.on_hit_or_killed)
        self:remove_trigger(event.hit, part.on_hit_or_killed)
        self:on_event(part.on_hit_or_killed, event.killed)
        self:on_event(part.on_hit_or_killed, event.hit)
    elseif self.object_c.shot_code & 255 ~= 8 then
        -- Not the mega blast (8). Shots of the pistol (1, 2) bounce off, with a sound that is never quite the same.
        if self.object_c.shot_code & 255 == 1 or self.object_c.shot_code & 255 == 2 then
            s[-1] = game.get_sound_pitch("bl01", 33, -1)
            local pitch_change = i32(game.random(15) - 7)
            s[-1] = s[-1] + pitch_change
            game.slide_sound_pitch("bl01", 33, s[-1], 0, 2)
            self:play_sound("bl01", 33)
            -- 30: deflected.
            local shot = s:with(self.object_c)
            shot:raise_event(30)
            shot = s:end_with()
        end
        self.health = 13320
        self:remove_trigger(event.killed, part.on_hit_or_killed)
        self:remove_trigger(event.hit, part.on_hit_or_killed)
        self:on_event(part.on_hit_or_killed, event.killed)
        self:on_event(part.on_hit_or_killed, event.hit)
        -- After some of these hits Blasto remarks on it.
        game.play_event_line(70, game.get_player_yaw())
    else
        -- Manner 19: two large explosions, tiny pieces.
        self:spawn("death", 19)
        self:remove_trigger(event.killed, part.on_hit_or_killed)
        self:remove_trigger(event.hit, part.on_hit_or_killed)
    end
    self.object_c = s:take()
end

-- His voice, when the player is within 6000 (squared: 36000000) and has no speed forward.
-- s[-2]: 0 = one of his lines, 1 = stops speaking, 2 = the sound of eating.
-- s[-1]: the result, -1 after mode 1, else 1; 0 when the player is too far away or moves.
function part.speak(self, s)
    s:reserve(2)
    local kept_object = self.object_a
    self.object_a = game.player
    local voice_result = b2i(self.player_distance_squared < 36000000 and self.object_a.forward_speed == 0)
    s:hold(kept_object)
    if voice_result ~= 0 then
        -- The command gives something in mode 1 only.
        voice_result = self:play_tiny_boss_voice(self.pos_x, self.pos_y, self.pos_z, s[-2]) or voice_result
        s[-1] = voice_result
    end
    self.object_a = s:take()
    return s:ret(s[-1])
end

-- Sees the player, or the player is near: runs after a PEAR that is not far, else after him.
-- Begins only when he is idle (1).
-- s[-2]: how often he was stopped by a wall or an edge. s[-1]: steps since he last spoke.
function part.chase(self, s)
    s:reserve(2)
    s[-2] = 0
    s[-1] = 0
    if self.script_short_a ~= 1 then
        return
    end
    if game.scripts_blocked ~= 0 then
        return
    end
    self.object_c = game.player
    self:stop_script("control")
    s:set_script_name("control")
    self.script_short_a = 2
    self:remove_trigger(event.player_near)
    self:remove_trigger(event.sees_player)
    self.collision_mask = self.collision_mask | 1
    -- 0x800001: need not look out any more.
    self:clear_sense_flags(8388609)
    self:set_turn_divisor(6)
    self.object_c = game.player
    s:push(0)
    s:call(part.speak, 1)
    while true do
        -- A PEAR within 6000, else the player.
        local pear = game.find_actor_by_model_prefix("PEAR", 4)
        self.object_c = pear
        if pear == 0 then
            self.object_c = game.player
        elseif 36000000 < self:distance_squared_to_actor(self.object_c) then
            self.object_c = game.player
        end
        self:turn_to_actor(self.object_c)
        -- 20 steps of 5 frames each, then he says something.
        local time_to_speak = b2i(s[-1] == 20)
        s[-1] = s[-1] + 1
        if time_to_speak == 0 then
            self:set_anim(16)
            s:wait(5)
        else
            s:push(0)
            s:call(part.speak, 1)
            s[-1] = 0
        end
        -- 0x40000: he was held back at the edge of the land.
        if self.sense_results & 262144 ~= 0 or self.wall_triangle ~= 0 then
            local stuck = b2i(s[-2] > 7)
            s[-2] = s[-2] + 1
            if stuck ~= 0 then
                -- Stops, then runs two short ways in a direction by chance, 90 to 270 degrees from the present one.
                self:set_anim(0)
                s:wait(12)
                local quarter_turned = self.rot_y + 1024
                self:turn_to_yaw(4095 & quarter_turned + game.random(2048))
                s:push(0)
                s:call(part.speak, 1)
                self:set_anim(16)
                s:wait(7)
                quarter_turned = self.rot_y + 1024
                self:turn_to_yaw(4095 & quarter_turned + game.random(2048))
                s:wait(7)
                s[-2] = 0
            end
        end
    end
end

-- After a meal: goes home, looks about and is ready for the next chase.
-- s[-3]: how many frames he walks home at most, 0 = stays where he is. s[-2]: square of the last distance to his home,
-- and 2500. s[-1]: frames left. Both callers give 0.
function part.go_home(self, s)
    s:reserve(3)
    if self.script_short_a == 5 then
        return
    end
    self:stop_script("control")
    s:set_script_name("control")
    self.script_short_a = 5
    self.collision_mask = self.collision_mask | 1
    self:clear_sense_flags(8388609)
    game.debug_print("gohome0")
    if s[-3] ~= 0 then
        self:set_turn_divisor(6)
        self:turn_to_home()
        game.debug_print("gohome1")
        self:set_anim(16)
        s[-2] = self:distance_squared_to_point(self.home_pos_x, self.home_pos_y, self.home_pos_z) + 2500
        s[-1] = s[-3]
        -- Every 4 frames, until he does not come nearer any more or the time is over.
        while true do
            local limit = s[-2]
            local nearer = self:distance_squared_to_point(self.home_pos_x, self.home_pos_y, self.home_pos_z) <= limit
            local frames_left = i32(s[-1] - 4)
            s[-1] = frames_left
            if not nearer or frames_left <= 0 then
                break
            end
            s[-2] = self:distance_squared_to_point(self.home_pos_x, self.home_pos_y, self.home_pos_z) + 2500
            game.debug_print("gohomexx")
            s:wait(4)
        end
        game.debug_print("gohome2")
        s:call(part.look_about)
        game.debug_print("gohome3")
        if s[-1] <= 0 then
            self:set_anim(0)
        else
            s:wait(s[-1])
        end
    end
    self:set_sense_flags(8388609)
    self.sense_results = 0
    self:on_event(part.on_touched, event.used)
    self.script_short_a = 1
    self:spawn_sibling(part.chase)
end

-- Event used: somebody touched him, s[-1], and is eaten: the player or a PEAR.
function part.on_touched(self, s)
    s:reserve(1)
    if self.script_short_a == 3 then
        return
    end
    self.object_a = s[-1]
    local kept_depth_offset = self.draw_depth_offset
    self.draw_depth_offset = self.object_a.draw_depth_offset
    -- Kind 1: the player.
    local is_not_player = self.object_a.collision_kind ~= 1
    s:hold(self.script_short_a)
    s:hold(kept_depth_offset)
    if is_not_player then
        s:call(part.eat_pear)
    else
        s:call(part.eat_player)
    end
    -- With a PEAR this is before he has eaten: eat_pear only begins it, so the state is not 3 for long.
    self.draw_depth_offset = s:take()
    self.script_short_a = s:take()
end

-- Takes a PEAR: it is stopped and pulled to him, and swallow_pear goes on when the figure PEART is loaded.
-- Anything else than a PEAR is left alone.
function part.eat_pear(self, s)
    local pear = s:with(self.object_a)
    local is_pear = pear:is_model_named("PEAR", 4)
    pear = s:end_with()
    local is_no_pear = b2i(is_pear == 0)
    if is_no_pear ~= 0 then
        self:on_event(part.on_touched, event.used)
        return s:ret(is_no_pear)
    end
    self:pause_scripts()
    self:stop_script("control")
    s:set_script_name("control")
    self.script_short_a = 3
    -- 4096 = 1.0, the usual size.
    self.scale_x = 4096
    self.scale_y = 4096
    self.scale_z = 4096
    pear = s:with(self.object_a)
    pear:set_sense_flags(131072)
    pear = s:end_with()
    pear = s:with(self.object_a)
    pear:pause_scripts()
    pear = s:end_with()
    pear = s:with(self.object_a)
    pear:set_anim(0)
    pear = s:end_with()
    self:turn_to_actor(self.object_a)
    local own_x = self.pos_x
    local own_y = self.pos_y
    local own_z = self.pos_z
    local unused_result = self.pos_z
    pear = s:with(self.object_a)
    pear:spawn_sibling(part.be_pulled_in, own_x, own_y, own_z)
    pear = s:end_with()
    self:on_event(part.swallow_pear, event.model_loaded)
    self:request_model("PEART", 0)
    return s:ret(unused_result)
end

-- The figure PEART is there: it takes the place of the PEAR, is pulled in and loses its head, then it is gone.
-- s[-1]: result of speak, -1 = the player is near and stands, so the sound of eating follows.
function part.swallow_pear(self, s)
    s:reserve(1)
    self.object_a.hidden = 1
    local kept_mask = self.collision_mask
    s:hold(kept_mask)
    local pear = s:with(self.object_a)
    local figure = pear:spawn_actor("PEART", "PEART")
    pear = s:end_with()
    self.object_b = figure
    pear = s:with(self.object_a)
    pear:set_sense_flags(131072)
    pear = s:end_with()
    figure = s:with(self.object_b)
    figure:set_anim(0)
    figure = s:end_with()
    self:turn_to_actor(self.object_b)
    pear = s:with(self.object_a)
    pear:spawn_sibling(part.vanish_after, 1, -1)
    pear = s:end_with()
    local own_x = self.pos_x
    local own_y = self.pos_y
    local own_z = self.pos_z
    figure = s:with(self.object_b)
    figure:spawn_sibling(part.be_pulled_in, own_x, own_y, own_z)
    figure = s:end_with()
    figure = s:with(self.object_b)
    figure:spawn_sibling(part.vanish_after, 11, 1)
    figure = s:end_with()
    -- After 19 frames it loses bone 3, its head, in green (0, 150, 0).
    figure = s:with(self.object_b)
    figure:spawn_sibling(part.lose_head, 19, 0, 150, 0, 3)
    figure = s:end_with()
    -- 10: he eats, once.
    self:set_anim(10, 1)
    s:wait(10)
    s:push(1)
    s:call(part.speak, 1)
    local voice_result = s.result
    s[-1] = voice_result
    s:wait(10)
    if s[-1] == -1 then
        s:push(2)
        s:call(part.speak, 1)
        game.debug_print("eat1")
    end
    self:wait_anim_finished()
    self:set_anim(8)
    s:wait(90)
    s:call(part.look_about)
    self:resume_scripts()
    self.collision_mask = s:take()
    s:wait(30)
    self:spawn_sibling(part.go_home, 0)
end

-- Runs on the PEAR and on its figure: it is gone for good after a time.
-- s[-3]: frames before that, s[-2]: animation that is played once at the end, -1 = none. s[-1] is not used.
function part.vanish_after(self, s)
    s:reserve(3)
    s:wait(s[-3])
    if s[-2] >= 0 then
        self:restart_anim(s[-2], 1)
        self:wait_anim_finished()
    end
    self:remove_self_with_respawn(-1)
end

-- Eats Blasto, who dies of it. He stands still for the camera, eats, waits until Blasto is back in the level, and is at
-- home again at once.
-- s[-8]: result of kill_player. s[-6]: result of speak. s[-5], s[-4]: x and z of the giant, s[-3], s[-2]: of
-- the player. s[-1]: 1 = the player is above lava. s[-7] is not used.
function part.eat_player(self, s)
    s:reserve(8)
    local player = s:with(self.object_a)
    local surface = player:get_surface_type(4)
    player = s:end_with()
    -- 7: lava.
    if surface ~= 7 then
        s[-1] = 0
    else
        s[-1] = 1
    end
    -- Not in these cases: above lava, while he rides or carries, in a scene, just after he came back (2), when he
    -- swims, flies or hangs on a ledge, and with 300 health or less.
    local must_not = b2i(s[-1] ~= 0 or self.object_a.mount ~= 0 or game.controls_locked ~= 0
        or (game.invulnerable == 2 or (game.movement_mode ~= 0 or self.object_a.health <= 300)))
    if must_not ~= 0 then
        self:on_event(part.on_touched, event.used)
        return s:ret(must_not)
    end
    s[-5] = self.pos_x
    s[-4] = self.pos_z
    s[-3] = self.object_a.pos_x
    s[-2] = self.object_a.pos_z
    -- Both are held in place until they stand at the same height, 100 at most between them. From 1500 on he lets go.
    while i32(math.abs(i32(self.object_a.pos_y - self.pos_y))) > 100 do
        self.pos_x = s[-5]
        self.pos_z = s[-4]
        self.object_a.pos_x = s[-3]
        self.object_a.pos_z = s[-2]
        local too_far_apart = b2i(i32(math.abs(i32(self.object_a.pos_y - self.pos_y))) >= 1500)
        if too_far_apart ~= 0 then
            self:on_event(part.on_touched, event.used)
            return s:ret(too_far_apart)
        end
        s:wait(1)
    end
    self:pause_scripts()
    self:stop_script("control")
    s:set_script_name("control")
    self.script_short_a = 3
    self:turn_to_player()
    self:set_anim(0)
    game.controls_locked = 1
    local own_x = self.pos_x
    local own_y = self.pos_y
    local own_z = self.pos_z
    player = s:with(self.object_a)
    player:spawn_sibling(part.be_pulled_in, own_x, own_y, own_z)
    player = s:end_with()
    while true do
        -- He dies with animation 2 of the set 13. Again in each frame until it can be done.
        local death_began = game.kill_player(13, 2)
        s[-8] = death_began
        if death_began ~= 0 then
            break
        end
        s:wait(1)
    end
    game.set_camera_offsets(60, 1500, -1200, 0, -2000)
    -- After 19 frames bone 15, the head, is gone, in dark red (50, 0, 0).
    player = s:with(self.object_a)
    player:spawn_sibling(part.lose_head, 19, 50, 0, 0, 15)
    player = s:end_with()
    self:set_anim(10, 1)
    self.object_a = game.player
    player = s:with(self.object_a)
    player:stop_script("turnch")
    player = s:end_with()
    s:wait(10)
    s:push(1)
    s:call(part.speak, 1)
    local voice_result = s.result
    s[-6] = voice_result
    s:wait(10)
    if s[-6] == -1 then
        s:push(2)
        s:call(part.speak, 1)
        game.debug_print("eat2")
    end
    self:wait_anim_finished()
    self:set_anim(0)
    self.object_a = game.player
    player = s:with(self.object_a)
    player:stop_script("turnch")
    player = s:end_with()
    s:wait(60)
    -- Not 0: Blasto is back and cannot be hurt for a while.
    while game.invulnerable == 0 do
        s:wait(4)
    end
    game.reset_camera_offsets()
    self.pos_x = self.home_pos_x
    self.pos_y = self.home_pos_y
    self.pos_z = self.home_pos_z
    while self.pos_x ~= self.home_pos_x or self.pos_z ~= self.home_pos_z do
        self.pos_x = self.home_pos_x
        self.pos_y = self.home_pos_y
        self.pos_z = self.home_pos_z
        s:wait(1)
    end
    -- Forgets that he saw the player (1) or that he was near (2).
    self.sense_results = self.sense_results & -4
    local new_mask = self.collision_mask | 4
    self.collision_mask = new_mask
    self:resume_scripts()
    self:spawn_sibling(part.go_home, 0)
    return s:ret(new_mask)
end

-- Runs on the one who is eaten, under the name "turnch": he is turned with his back to the giant and drawn to a place
-- 300 before him, by 1/8 of the way in each frame. Goes on until it is stopped.
-- s[-7], s[-6], s[-5]: place of the giant. s[-4]: direction. s[-3], s[-2], s[-1]: the place to go to.
function part.be_pulled_in(self, s)
    s:reserve(7)
    s:set_script_name("turnch")
    while true do
        self.vel_x = 0
        self.vel_y = 0
        self.vel_z = 0
        -- vel serves only to work out the 300 ahead of him.
        self:add_velocity_along(0, 0, 300)
        s[-3] = s[-7] + self.vel_x
        s[-2] = s[-6] + self.vel_y
        s[-1] = s[-5] + self.vel_z
        self.pos_x = game.approach(self.pos_x, s[-3], 8)
        self.pos_y = game.approach(self.pos_y, s[-2], 8)
        self.pos_z = game.approach(self.pos_z, s[-1], 8)
        -- 1000 of 4096: about a quarter of what is left of the turn.
        local yaw_away = 4095 & self:angle_to(s[-7] - self.pos_x, s[-5] - self.pos_z)
        local new_yaw = game.turn_angle_toward(self.rot_y, yaw_away, 1000)
        s[-4] = new_yaw
        self.rot_y = new_yaw
        self.move_speed = 0
        self.forward_speed = 0
        self.vel_x = 0
        self.vel_z = 0
        self.vel_y = 0
        self.rot_x = 0
        s:wait(1)
    end
end

-- Runs on the one who is eaten: his head disappears, with his gun, and drops spray for a second.
-- s[-7]: frames before that. s[-6], s[-5], s[-4]: colour of the drops. s[-3]: the bone of the head.
-- s[-2]: puffs left. s[-1]: the emitter.
function part.lose_head(self, s)
    s:reserve(7)
    s:wait(s[-7])
    self.scaled_bone = s[-3]
    -- A bone of size 0 is not seen, nor what hangs on it.
    self.bone_scale_x = 0
    self.bone_scale_y = 0
    self.bone_scale_z = 0
    local kept_object = self.object_a
    self.object_a = self.gun
    local has_no_gun = self.gun == 0
    s:hold(kept_object)
    if not has_no_gun then
        self.object_a.hidden = 1
    end
    self.object_a = s:take()
    s[-2] = 15
    while true do
        local puffs_left = s[-2]
        s[-2] = s[-2] - 1
        if puffs_left == 0 then
            break
        end
        local drops = game.create_emitter(15, self.pos_x, self.pos_y - 250, self.pos_z, 16, 0)
        s[-1] = drops
        game.set_emitter_color(drops, s[-6], s[-5], s[-4])
        s:wait(2)
    end
    self:stop_script("turnch")
end

-- Stands and plays animations 2 and 1, then rests in 0.
function part.look_about(self, s)
    self:set_anim(2)
    self:wait_anim_finished()
    self:set_anim(1)
    self:wait_anim_finished()
    return s:ret(self:set_anim(0))
end
