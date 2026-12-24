-- Script ROBOTB (OBJ) of the item FORT5 in MATT.
-- The large robot of the last fight, 32000 health: its body, with the legs (ROBOTA) as an attached actor. It walks to
-- the player, stamps on him, strikes at him when he flies near, and shoots with its arms and shoulders. When it is
-- beaten its head flies off (ROBOTH) and the rest explodes.
--
-- What the fields hold here:
--   object_a        the player
--   object_b        the legs
--   object_c        the shot just fired; at the end the head
--   script_short_a  health after the last hit
--   script_short_b  number of the next move, see do_move
--   script_short_c  set to 10, not used
-- Animations: 0 stands, 7 and 8 stamp with the left and the right leg, 9 and 10 strike, 11 walks, 12 shoots from the
-- shoulders, 13 with the arms, 15 breaks down.
script("ROBOTB", "OBJ", function(self, s)
    local found
    self:set_sense_flags(131072)
    self:spawn_sibling("setupAI")
    s:wait(1)
    -- ROBOSS 0: the robot stands; the script death makes it 1 when it is destroyed.
    found, self.script_short_c = self:get_shared_value("ROBOSS", 0)
    if found ~= 0 then
        self:set_shared_value("ROBOSS", 0, 0)
    else
        self:create_shared_value("ROBOSS", 0, 0)
    end
    self.script_short_c = 10
    -- 0x802: fire does nothing to it (0x800), and it dies by its own script (2), not frozen or as ash.
    self.flags = self.flags | 2050
    self.object_a = game.player
    self.script_short_a = self.health
    self:on_event(part.on_hit, event.hit, 1)
    -- Collides with walls (1), floor (2), actors (4) and 0x80.
    self.collision_mask = 135
    -- 0x50018: watches the floor below (8), turns to its target (0x10), runs its animation (0x10000), stays on its kind
    -- of ground (0x40000). 0x20000: stays when the player is far away.
    self:replace_sense_flags(327704)
    self:set_sense_flags(131072)
    self:hold_texture("EYEBOT")
    self:on_event(part.start_fight, event.model_loaded)
    self:request_model("ROBOTA", 0)
end)

-- The models that are needed later are loaded during the fight, one after the other, and kept by actors nobody sees:
-- the missile NUKE2 last. The numbers are names of the attachments, here "nuk".
function part.on_missile_loaded(self, s)
    self:spawn_attached_actor("NUKE2", "hideIt", 7042414)
end

-- The falling block of byeRoof. 7955816 is the name "hey".
function part.on_block_loaded(self, s)
    self:spawn_attached_actor("FALLBLK", "hideIt", 7955816)
    self:on_event(part.on_missile_loaded, event.model_loaded)
    self:request_model("NUKE2", 1)
end

-- The legs are there: puts the robot together, removes Bosc and his throne scene, and begins to fight after 4 seconds.
function part.start_fight(self, s)
    -- The bar with its health on the screen.
    self:spawn("health", 0, self.health)
    local bosc = game.find_actor_by_model("BOSC")
    self.object_b = bosc
    if bosc ~= 0 then
        local old_bosc = s:with(self.object_b)
        old_bosc:remove_self_with_respawn(-1)
        local _ = s:end_with()
    end
    -- The camera stays lower and farther behind than usual, so that the robot fits into the picture.
    game.set_camera_offsets(180, 0, -1200, 0, -2500)
    self.object_b = self:spawn_attached_actor("ROBOTA", "ROBOTA", 48)
    self.object_b.param_a = 0
    self.object_b.param_b = 0
    self:on_event(part.on_killed, event.killed)
    self:on_event(part.on_block_loaded, event.model_loaded)
    self:request_model("FALLBLK", 1)
    self:spawn(part.half_health_remark)
    self:spawn(part.fit_collision_box)
    s:wait(120)
    self:clear_sense_flags(3)
    self:stop_script("control")
    s:set_script_name("control")
    self:spawn_sibling(part.fight)
    self:turn_to_player()
    self:set_anim(11)
end

-- Makes the collision box wider by half while the player is more than 1350 above its feet, as the body is wider than
-- the legs. s[-2]: the usual width, s[-1]: the large one.
function part.fit_collision_box(self, s)
    s:reserve(2)
    s[-2] = self.width
    s[-1] = s[-2] + sar(s[-2], 1)
    self.depth = self.width + 450
    while true do
        if i32(self.pos_y - self.object_a.pos_y) <= 1350 then
            if self.width > s[-2] then
                self.width = self.width - 75
                self.depth = self.width + 450
            end
        elseif self.width < s[-1] then
            self.width = self.width + 75
            self.depth = self.width + 450
        end
        s:wait(1)
    end
end

-- Waits until half of its health is gone (s[-1]), then Blasto says a line about it (72), as soon as he can.
function part.half_health_remark(self, s)
    s:reserve(1)
    s:set_script_name("smarty")
    s[-1] = sar(self.health, 1)
    while self.health > s[-1] do
        s:wait(20)
    end
    while -1 ~= game.play_event_line(72, game.get_player_yaw()) do
        s:wait(15)
    end
end

-- Gives half of what the hit has taken back: the health becomes the middle of before and after.
function part.on_hit(self, s)
    s:reserve(1)
    if self.health <= 0 then
        return
    end
    -- s[-1]: health before and after, added up.
    s[-1] = self.script_short_a + self.health
    self.health = sar(s[-1], 1)
    self.script_short_a = self.health
end

-- What a stamping leg does, 21 ticks after the leg has begun to move. s[-4]: how far the foot is to the right of the
-- middle; s[-3], s[-2], s[-1]: the place of the foot, 800 in front.
function part.stamp_hit(self, s)
    local player, _
    s:reserve(4)
    if game.level_ending ~= 0 then
        return
    end
    -- Narrower meanwhile, so that the player can get below the foot.
    self.width = sar(self.width, 1)
    s:wait(21)
    s[-3] = s[-4]
    s[-2] = 0
    s[-1] = 800
    s[-3], s[-2], s[-1] = self:local_to_world(s[-3], s[-2], s[-1], 1)
    local foot_x = s[-3]
    local foot_y = s[-2]
    local foot_z = s[-1]
    player = s:with(self.object_a)
    local distance_squared = player:distance_squared_to_point(foot_x, foot_y, foot_z)
    _ = s:end_with()
    -- Within 900 of the foot and not more than 400 above or below it: 800 damage.
    if distance_squared < 810000
        and (game.invulnerable == 0 and i32(math.abs(i32(self.object_a.pos_y - self.pos_y))) < 400) then
        player = s:with(self.object_a)
        player:damage_self(800)
        _ = s:end_with()
        local smoke_x = self.object_a.pos_x
        local smoke_y = self.object_a.pos_y
        local smoke_z = self.object_a.pos_z
        player = s:with(self.object_a)
        game.create_emitter(2, smoke_x, smoke_y, smoke_z, 16, 0)
        _ = s:end_with()
        self:play_sound("bl01", 37)
        if self.object_a.health < 0 then
            self:play_sound("bl01", 39)
            game.kill_player(0, 5)
        end
    end
    self.width = self.width << 1
end

-- One move, by the number in script_short_b (fight chooses it): 0 stamps with the left leg, 1 with the right one,
-- 2 walks on, 3 and 4 shoots, 5 and 6 stands for a moment and shoots, 7 strikes to the left, 8 to the right.
-- Walks again afterwards. It does not shoot at an invisible player.
function part.do_move(self, s)
    game.set_camera_offsets(180, 0, -1200, 0, -2500)
    local move = self.script_short_b
    if move == 0 then
        self:spawn(part.stamp_hit, -450)
        self:restart_anim(7)
        self:wait_anim_finished()
        game.shake_camera(150)
        return s:ret(self:set_anim(11))
    end
    if move == 1 then
        self:spawn(part.stamp_hit, 450)
        self:restart_anim(8)
        self:wait_anim_finished()
        game.shake_camera(150)
        return s:ret(self:set_anim(11))
    end
    if move == 2 then
        self:set_anim(11)
        return s:ret(self:set_anim(11))
    end
    if move ~= 3 then
        if move ~= 4 then
            if move ~= 5 then
                if move ~= 6 then
                    if move == 7 then
                        self:set_turn_divisor(8)
                        self:spawn(part.strike_hit, -1)
                        self:restart_anim(9)
                        self:wait_anim_finished()
                        self:turn_to_player()
                        return s:ret(self:set_anim(11))
                    end
                    if move ~= 8 then
                        return s:ret(self:set_anim(11))
                    end
                    self:set_turn_divisor(8)
                    self:spawn(part.strike_hit, 1)
                    self:restart_anim(10)
                    self:wait_anim_finished()
                    self:turn_to_player()
                    return s:ret(self:set_anim(11))
                end
            end
            self:set_anim(0)
            s:wait(12)
            if game.invisible == 0 then
                s:call(part.shoot)
            end
            return s:ret(self:set_anim(11))
        end
    end
    if game.invisible == 0 then
        s:call(part.shoot)
    end
    return s:ret(self:set_anim(11))
end

-- What a strike of the arm does, 12 ticks after its beginning. s[-4]: -1 to the left, 1 to the right; s[-3], s[-2],
-- s[-1]: first the place of the hand, then the push the player gets.
function part.strike_hit(self, s)
    local player, _
    s:reserve(4)
    s:wait(12)
    s[-3] = 0
    s[-2] = -2000
    s[-1] = 1500
    s[-3], s[-2], s[-1] = self:local_to_world(s[-3], s[-2], s[-1], 1)
    local hand_x = s[-3]
    local hand_y = s[-2]
    local hand_z = s[-1]
    player = s:with(self.object_a)
    local distance_squared = player:distance_squared_to_point(hand_x, hand_y, hand_z)
    _ = s:end_with()
    -- Within 1200: he is thrown aside, and it costs half of a full health.
    if distance_squared < 1440000 then
        s[-3] = 200 * s[-4]
        s[-2] = 0
        s[-1] = 0
        s[-3], s[-2], s[-1] = self:local_to_world(s[-3], s[-2], s[-1], 0)
        self.object_a.vel_x = self.object_a.vel_x + s[-3]
        self.object_a.vel_z = self.object_a.vel_z + s[-1]
        if game.invulnerable == 0 then
            player = s:with(self.object_a)
            player:damage_self(3000)
            _ = s:end_with()
        end
    end
end

-- The fight: walks a little when the player is farther than 1200, then makes one move, and so on.
function part.fight(self, s)
    s:set_script_name("random")
    while true do
        if 1440000 < self:get_player_distance_squared() then
            self:set_anim(11)
            s:wait(10 + game.random(7))
        end
        self:pause_script("control")
        self:push_anim()
        -- 2 to 6: walks on or shoots.
        self.script_short_b = 2 + game.random(5)
        -- Nearer than 3000 there is something better, by the height of the player.
        if self.player_distance_squared < 9000000 then
            if self.object_a.pos_y >= i32(self.pos_y - 1100) or i32(self.pos_y - 2200) >= self.object_a.pos_y then
                -- On its own level and nearer than 1700: stamps.
                if i32(math.abs(i32(self.object_a.pos_y - self.pos_y))) < 250 and self.player_distance_squared < 2890000 then
                    self.script_short_b = game.random(2)
                end
            -- 1100 to 2200 above its feet: strikes, one time of two.
            elseif game.random(2) ~= 0 then
                self.script_short_b = 7 + (game.frame & 1)
            end
        end
        s:call(part.do_move)
        self:pop_anim()
        self:resume_script("control")
    end
end

-- Shoots with both arms: a fireball (13) of 800 damage when the player is within 3500, else a laser (11) of 600.
function part.shoot_arms(self, s)
    if 12250000 >= self.player_distance_squared then
        self:spawn(part.fire_arm_shots, 13, 800)
    else
        self:spawn(part.fire_arm_shots, 11, 600)
    end
    local result = self:restart_anim(13)
    s.result = result
    self:wait_anim_finished()
    result = s.result
    return s:ret(result)
end

-- The two shots, from the right arm after 5 ticks and from the left one after 20. s[-2]: number of the shot, s[-1]: its
-- damage. -1778384896 (0x96000000) is a dark red colour. The sound is played here, the shots themselves are mute.
function part.fire_arm_shots(self, s)
    s:reserve(2)
    s:wait(5)
    game.set_shots_muted(1)
    self:play_sound("enrb", 1)
    self.object_c = self:fire_shot_from_bone_point(-1778384896 | s[-2], 400, -1550, 550, 0)
    self.object_c.damage = s[-1]
    game.set_shots_muted(0)
    s:wait(15)
    game.set_shots_muted(1)
    self:play_sound("enrb", 1)
    self.object_c = self:fire_shot_from_bone_point(-1778384896 | s[-2], -400, -1550, 550, 0)
    self.object_c.damage = s[-1]
    game.set_shots_muted(0)
end

-- Shoots two lasers at once from above.
function part.shoot_twin_lasers(self, s)
    self:spawn_sibling(part.fire_twin_lasers)
    local result = self:restart_anim(12)
    s.result = result
    self:wait_anim_finished()
    result = s.result
    return s:ret(result)
end

-- The two lasers, when the animation has come so far. -1778384885 = 0x9600000B: laser, dark red.
function part.fire_twin_lasers(self, s)
    s:wait(25)
    game.set_shots_muted(1)
    self:play_sound("enrb", 0)
    self.object_c = self:fire_shot_from_bone_point(-1778384885, -150, -1950, 2150, 0)
    self.object_c.damage = 600
    self.object_c = self:fire_shot_from_bone_point(-1778384885, 150, -1950, 2150, 0)
    self.object_c.damage = 600
    game.set_shots_muted(0)
end

-- The missile, when the animation has come so far. 27: heat seeker.
function part.fire_missile(self, s)
    s:wait(25)
    self:fire_shot_from_bone_point(27, 0, -2000, 1700, 0)
end

-- Shoots a missile that follows the player.
function part.shoot_missile(self, s)
    self:spawn_sibling(part.fire_missile)
    local result = self:restart_anim(12)
    s.result = result
    self:wait_anim_finished()
    result = s.result
    return s:ret(result)
end

-- Chooses the weapon: a missile when the player is more than 2000 above its feet; else the arms, or by chance the twin
-- lasers when he is farther away than 3500.
function part.shoot(self, s)
    local result
    if i32(self.pos_y - self.object_a.pos_y) <= 2000 then
        local lasers_wanted = game.random(2)
        if lasers_wanted == 0 or 12250000 >= self.player_distance_squared then
            s:call(part.shoot_arms)
            result = s.result
        else
            s:call(part.shoot_twin_lasers)
            result = s.result
        end
    else
        s:call(part.shoot_missile)
        result = s.result
    end
    return s:ret(result)
end

-- Its health is used up: stands still and shakes the picture until the head is loaded.
function part.on_killed(self, s)
    -- Looks like a mistake of the original: a field of unknown meaning, usually 0, stands for the number of the event.
    self:remove_trigger(self.unknown_474)
    self:remove_trigger(event.killed)
    self:stop_script("die")
    s:set_script_name("die")
    self:stop_script("control")
    self:stop_script("hit")
    self.collision_kind = 0
    self:spawn(at("death", "keep_shaking_camera"))
    self:on_event(part.on_head_loaded, event.model_loaded)
    self:request_model("ROBOTH", 0)
    self:set_anim(0)
end

-- The head leaves the body and fights on by its own script; the body breaks down and explodes.
function part.on_head_loaded(self, s)
    s:reserve(3)
    self:stop_script("health")
    self:stop_script("smarty")
    self:pause_scripts()
    self:set_anim(0)
    self:wait_anim_finished()
    self.forward_speed = 0
    self.vel_x = 0
    self.vel_y = 0
    self.vel_z = 0
    self.object_c = self:spawn_actor("ROBOTH", "ROBOTH")
    -- 2350 above the feet and 1400 in front, turned with the body.
    self.object_c.pos_x = 0
    self.object_c.pos_y = -2350
    self.object_c.pos_z = 1400
    self.object_c.pos_x, self.object_c.pos_y, self.object_c.pos_z = self:local_to_world(self.object_c.pos_x, self.object_c.pos_y, self.object_c.pos_z, 1)
    -- From this height the head works out how high it may fly.
    self.object_c.script_int_a = self.pos_y - 700
    self.object_c.work_vector_x = self.work_vector_x
    self.object_c.work_vector_y = self.work_vector_y
    self.object_c.work_vector_z = self.work_vector_z
    -- Bone 9 is the head of this model; with the scale 0 it is not seen any more.
    self.scaled_bone = 9
    self.bone_scale_x = 0
    self.bone_scale_y = 0
    self.bone_scale_z = 0
    -- Bit 4 off: goes through other actors.
    self.collision_mask = self.collision_mask & -5
    self.damage = 0
    s:wait(20)
    self:set_anim(15)
    self:wait_anim_finished()
    -- Bit 0x10000 off: the animation stands still at its end.
    self.sense_flags = self.sense_flags & -65537
    -- Event 30: the legs go too.
    local legs = s:with(self.object_b)
    legs:raise_event(30)
    local _ = s:end_with()
    -- Ending 15 of the script death: explosions, the roof comes down (byeRoof), ROBOSS becomes 1, and BROBOT gets
    -- event 30.
    self:spawn(at("death"), 15)
end
