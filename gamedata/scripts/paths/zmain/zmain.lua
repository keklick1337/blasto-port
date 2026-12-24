-- Script ZMAIN (OBJ) of the item ZMAIN in PATHS.
-- The swamp boss at the end of SPORT3 (item ZBODY): a body that hangs over the swamp on four limbs (ZLIMB) and has a
-- heart at each side (ZHEART). He whirls round, spits slime (phlegm) and throws bombs (jello). Only hits on the hearts
-- hurt him; when both are dead he bursts (byeboss) and platforms to the way out rise.
-- script_int_a to script_int_d: the four limbs. object_b, object_c: heart 1 and heart 2, 0 when dead.
-- script_short_a: the animation the limbs shall play. script_short_b, script_short_c: health of heart 1 and heart 2.
-- script_short_d: how fast he may sway.
script("ZMAIN", "OBJ", function(self, s)
    s:call(at("setupAI"))
    self.floor_found = 0
    self.hidden = 1
    self.draw_depth_offset = 1700
    -- 0x400: a solid thing.
    self.collision_kind = 1024
    self.collision_mask = 4
    -- 0x30030: turns to his target (0x10), so does the look bone (0x20), runs his animation (0x10000), stays when the
    -- player is far away (0x20000).
    self:replace_sense_flags(196656)
    self:on_event(part.on_too_far, event.too_far)
    self:on_event(part.on_body_hit, event.hit, 1)
    self:on_event(part.load_jello_model, event.model_loaded)
    self:request_model("ZLIMB", 0)
    s:wait(1)
    -- setupAI began to show him; he comes when all models are there.
    self:stop_script("tportin")
end)

-- The model of the limbs is there: now that of the bomb.
function part.load_jello_model(self, s)
    self:on_event(part.appear, event.model_loaded)
    self:request_model("JELLO", 1)
end

-- All models are there: puts the limbs on, shows himself and begins the fight.
function part.appear(self, s)
    s:reserve(1)
    -- A hidden actor on him keeps the model of the bomb loaded.
    local kept_object = self.object_a
    self.object_a = self:spawn_attached_actor("JELLO", "", 1953065075)
    self.object_a.hidden = 1
    self.object_a = kept_object
    -- param_a: number of the limb, param_b: its direction, 45 degrees and three times a quarter turn more.
    local limb = self:spawn_attached_actor("ZLIMB", "ZLIMB", 48)
    self.script_int_a = limb
    self.object_a = limb
    self.object_a.param_a = 0
    self.object_a.param_b = 512
    limb = s:with(self.object_a)
    limb:spawn("zoomup")
    limb = s:end_with()
    limb = self:spawn_attached_actor("ZLIMB", "ZLIMB", 49)
    self.script_int_b = limb
    self.object_a = limb
    self.object_a.param_a = 1
    self.object_a.param_b = 1536
    limb = s:with(self.object_a)
    limb:spawn("zoomup")
    limb = s:end_with()
    limb = self:spawn_attached_actor("ZLIMB", "ZLIMB", 50)
    self.script_int_c = limb
    self.object_a = limb
    self.object_a.param_a = 2
    self.object_a.param_b = 2560
    limb = s:with(self.object_a)
    limb:spawn("zoomup")
    limb = s:end_with()
    limb = self:spawn_attached_actor("ZLIMB", "ZLIMB", 51)
    self.script_int_d = limb
    self.object_a = limb
    self.object_a.param_a = 3
    self.object_a.param_b = 3584
    limb = s:with(self.object_a)
    limb:spawn("zoomup")
    limb = s:end_with()
    self:set_anim(12)
    self.script_short_a = 1
    self:spawn("tportin")
    -- There is no script of this name; nothing happens.
    self:spawn("zoomin")
    self.hidden = 0
    self:spawn_sibling(part.fight)
end

-- Makes the hearts, starts the attacks and lets him sway around his home until he is dead.
-- s[-1]: whether Blasto has said his line, -1 = not yet.
function part.fight(self, s)
    s:reserve(1)
    self.object_b = self:spawn_actor("", "ZHEART")
    self.object_b.script_short_a = 1
    self.object_c = self:spawn_actor("", "ZHEART")
    self.object_c.script_short_a = 2
    local heart = s:with(self.object_b)
    heart:replace_sense_flags(131072)
    heart = s:end_with()
    heart = s:with(self.object_c)
    heart:replace_sense_flags(131072)
    heart = s:end_with()
    self:set_look_divisor(8)
    -- Bone 6 is where the shots leave; it follows the player, and bone 3 too.
    self.shot_parameter = 6
    self:set_look_bone(6)
    self:set_second_look_bone(3)
    self:look_at_player()
    self:second_look_at_player()
    self.scaled_bone = 6
    self.bone_scale_x = 4096
    self.bone_scale_y = 4096
    self.bone_scale_z = 4096
    -- 14: each heart stands 8 hits, see on_first_heart_hit.
    self.script_short_b = 14
    self.script_short_c = 14
    -- Blasto's line for him; it also changes the music for the fight.
    s[-1] = game.play_event_line(51, game.get_player_yaw())
    self:on_event(part.die, event.killed)
    self:on_event(part.let_platforms_rise, event.killed)
    self:on_event(part.on_first_heart_hit, event.deflected)
    self:on_event(part.on_second_heart_hit, event.script_31)
    self:spawn_sibling(part.attack, 0)
    self.vel_x = 20
    self.vel_y = 20
    self.vel_z = 20
    self.script_short_d = 20
    -- The speed changes by 1 in each frame, always towards home, and has a limit for each axis: he swings to and fro.
    while true do
        game.set_camera_offsets(90, 0, -500, 0, -1500)
        self.vel_x = self.vel_x - sign(i32(self.pos_x - self.home_pos_x))
        self.vel_x = math.min(self.script_short_d * 1, math.max(-(self.script_short_d * 1), self.vel_x))
        self.vel_y = self.vel_y - sign(i32(self.pos_y - self.home_pos_y))
        self.vel_y = math.min(self.script_short_d * 3, math.max(-(self.script_short_d * 3), self.vel_y))
        self.vel_z = self.vel_z - sign(i32(self.pos_z - self.home_pos_z))
        self.vel_z = math.min(self.script_short_d * 2, math.max(-(self.script_short_d * 2), self.vel_z))
        -- Leans with the movement.
        self.rot_x = self.vel_x * 4
        self.rot_z = self.vel_z * 4
        s:wait(1)
        if s[-1] == -1 then
            s[-1] = game.play_event_line(51, game.get_player_yaw())
        end
    end
end

-- The player is far away. While he is in the air or nearer than 20000 (squared: 400000000) the fight goes on, else the
-- boss is taken away with his hearts. s[-1]: the polygon under the player's feet, 0 = in the air.
function part.on_too_far(self, s)
    s:reserve(1)
    local kept_object = self.object_a
    self.object_a = game.player
    s[-1] = self.object_a.ground_triangle
    self.object_a = kept_object
    game.debug_print("rem", s[-1], self.player_distance_squared, 400000000)
    if s[-1] == 0 or self.player_distance_squared < 400000000 then
        self:on_event(part.on_too_far, event.too_far)
        return
    end
    local heart
    if self.object_b ~= 0 then
        heart = s:with(self.object_b)
        heart:remove_self()
        heart = s:end_with()
    end
    if self.object_c ~= 0 then
        heart = s:with(self.object_c)
        heart:remove_self()
        heart = s:end_with()
    end
    self.object_b = 0
    self.object_c = 0
    game.reset_camera_offsets()
    game.set_music_variable(7, 0)
    self:remove_self()
end

-- Both hearts are dead: everything stops, the limbs fall off (event 30), and byeboss lets him burst.
function part.die(self, s)
    s:set_script_name("killbod")
    s:stop_other_scripts()
    self.object_a = self.script_int_a
    local limb = s:with(self.object_a)
    limb:raise_event(30)
    limb = s:end_with()
    self.object_a = self.script_int_b
    limb = s:with(self.object_a)
    limb:raise_event(30)
    limb = s:end_with()
    self.object_a = self.script_int_c
    limb = s:with(self.object_a)
    limb:raise_event(30)
    limb = s:end_with()
    self.object_a = self.script_int_d
    limb = s:with(self.object_a)
    limb:raise_event(30)
    limb = s:end_with()
    self.vel_x = 0
    self.vel_z = 0
    self.vel_y = 0
    game.set_music_variable(7, 0)
    s:wait(5)
    self:spawn_sibling("byeboss")
    game.reset_camera_offsets()
end

-- Also when he dies: the platforms SWPPLAT and ENDPLAT wait until there is a shared value SPHINCT 0; what it is does
-- not matter.
function part.let_platforms_rise(self, s)
    self:create_shared_value("SPHINCT", 0, 0)
end

-- Shoots some times, then signals the script that waits for it. Before each shot his head (bone 6) shrinks to half
-- within 6 frames, and jumps back to its size as the shot leaves.
-- s[-11]: number of shots. s[-10]: which weapon, 0 = slime, 1 = bomb. s[-9]: frames of the shrinking.
-- s[-4], s[-3], s[-2]: where the shot leaves. s[-1]: the usual speed of the animation. s[-8] to s[-5] are not used.
function part.shoot(self, s)
    s:reserve(11)
    self:stop_script("shoot")
    s:set_script_name("shoot")
    -- param_a: 0 here, 1 in attack and spin_once; nothing reads it.
    self.param_a = 0
    self.script_short_a = 1
    self:set_turn_divisor(7)
    self:set_look_bone(self.shot_parameter)
    s[-7] = 0
    s[-6] = 100
    s[-5] = -100
    self:look_at_player()
    -- Three times the usual speed, 256.
    s[-1] = self:exchange_character_anim_speed(0, 768)
    while true do
        local shots_left = s[-11]
        s[-11] = s[-11] - 1
        if shots_left <= 0 then
            break
        end
        self:set_anim(12)
        s[-9] = 0
        while s[-9] <= 5 do
            -- 4090 at first, 4096 = 1.0, and a tenth less in each frame.
            local head_scale = i32(409 * i32(10 - s[-9]))
            self.bone_scale_x = head_scale
            self.bone_scale_y = head_scale
            self.bone_scale_z = head_scale
            s[-9] = s[-9] + 1
            s:wait(1)
        end
        if s[-10] ~= 1 then
            local kept_object = self.object_a
            s[-4], s[-3], s[-2] = self:get_character_muzzle(0)
            local weapon = self:get_character_weapon(0)
            self.object_a = self:fire_shot_from_bone_offset(self.shot_parameter, weapon, s[-4], s[-3], s[-2])
            self.object_a = kept_object
        else
            s[-4], s[-3], s[-2] = self:get_character_muzzle(1)
            local weapon = self:get_character_weapon(1)
            self:fire_shot_from_bone_offset(self.shot_parameter, weapon, s[-4], s[-3], s[-2])
        end
        self.bone_scale_x = 4096
        self.bone_scale_y = 4096
        self.bone_scale_z = 4096
        self:wait_anim_finished()
    end
    self:exchange_character_anim_speed(0, s[-1])
    self:set_anim(0)
    self:set_look_bone(0)
    s:signal_parent_script()
end

-- The attacks, for ever: whirls round, spits, whirls the other way, spits, whirls again, throws two bombs. Each step is
-- a child script that signals when it is done. Begins anew, and harder, when a heart is dead.
-- s[-6]: 0 = both hearts live, 1 = one is dead. s[-5]: speed of the turn, its sign changes every time.
-- s[-4]: how many times he spits. s[-3]: animation of the limbs during the turn. s[-2]: how far he turns.
-- s[-1]: -1, the factor that changes the direction.
function part.attack(self, s)
    s:reserve(6)
    self:stop_script("spin")
    s:set_script_name("spin")
    game.debug_print("spinleft")
    self.param_a = 1
    self:set_look_bone(0)
    self:set_anim(0)
    self.script_short_a = 2
    self:turn_to_player()
    s:wait(8)
    -- 350 of 4096, 30 degrees: he draws back.
    self:turn_to_yaw(self.rot_y + 350)
    s:wait(8)
    if s[-6] ~= 0 then
        -- One full turn, faster, and three times slime.
        s[-5] = 100
        s[-4] = 3
        s[-2] = 4096
        s[-1] = -1
        s[-3] = 1
    else
        -- Two full turns and twice slime.
        s[-5] = 80
        s[-4] = 2
        s[-2] = 8192
        s[-1] = -1
        s[-3] = 0
    end
    while true do
        s:take_signal()
        local turn_speed = i32(s[-5] * s[-1])
        s[-5] = turn_speed
        self:spawn_child(part.spin_once, s[-2], turn_speed, s[-3])
        s:wait_signal()
        s:take_signal()
        self:spawn_child(part.shoot, s[-4], 0)
        s:wait_signal()
        s:take_signal()
        turn_speed = i32(s[-5] * s[-1])
        s[-5] = turn_speed
        self:spawn_child(part.spin_once, s[-2], turn_speed, s[-3])
        s:wait_signal()
        s:take_signal()
        self:spawn_child(part.shoot, s[-4], 0)
        s:wait_signal()
        s:take_signal()
        turn_speed = i32(s[-5] * s[-1])
        s[-5] = turn_speed
        self:spawn_child(part.spin_once, s[-2], turn_speed, s[-3])
        s:wait_signal()
        s:take_signal()
        self:spawn_child(part.shoot, 2, 1)
        s:wait_signal()
    end
end

-- One whirl, with a line of his voice, then he faces the player and signals the script that waits for it.
-- s[-5]: angle that is left. s[-4]: angle for each frame, with its sign. s[-3]: animation of the limbs meanwhile.
-- s[-1]: the direction at the end; it is worked out, but not used. Nor is s[-2].
function part.spin_once(self, s)
    s:reserve(5)
    self:stop_script("spinit")
    s:set_script_name("spinit")
    game.play_crystal_boss_voice(self.pos_x, self.pos_y, self.pos_z)
    self.param_a = 1
    self:set_look_bone(0)
    s[-1] = self.rot_y + s[-5] & 4095
    self.script_short_a = s[-3]
    self:set_anim(1)
    self:set_turn_divisor(3)
    while true do
        local angle_left = i32(s[-5] - math.abs(s[-4]))
        s[-5] = angle_left
        if angle_left <= 0 then
            break
        end
        local new_yaw = i32(self.rot_y + s[-4])
        self.rot_y = new_yaw
        self:turn_to_yaw(4095 & new_yaw)
        s:wait(1)
    end
    self:set_turn_divisor(6)
    self:turn_to_player()
    s:wait(10)
    self:turn_to_yaw(self.rot_y)
    self.script_short_a = 2
    s:signal_parent_script()
end

-- His body was hit, s[-2]: by what. The shot bounces off (event 30), his health is filled up, and he sways twice as
-- fast for one and a half seconds. Hit again within that time he keeps the higher speed for the rest of the fight.
function part.on_body_hit(self, s)
    s:reserve(2)
    self:stop_script("beenhit")
    s:set_script_name("beenhit")
    local kept_object = self.object_a
    self.object_a = s[-2]
    s:hold(kept_object)
    local shot = s:with(self.object_a)
    shot:raise_event(30)
    shot = s:end_with()
    self.object_a = s:take()
    self.health = 4000
    local kept_sway_speed = self.script_short_d
    self.script_short_d = 40
    s:hold(kept_sway_speed)
    s:wait(45)
    self.script_short_d = s:take()
end

-- Event 30 (deflected) from ZHEART: heart 1 was hit. It loses 2 of its health while 4 or more are left, else 1.
-- s[-1]: what it loses. s[-2]: how far its picture has changed, 0 unhurt to 7.
function part.on_first_heart_hit(self, s)
    s:reserve(2)
    if self.script_short_b >= 4 then
        s[-1] = 2
    else
        s[-1] = 1
    end
    local health_left = i32(self.script_short_b - s[-1])
    self.script_short_b = health_left
    if health_left <= 0 and self.script_short_c <= 0 then
        self:raise_event(event.killed)
    end
    if self.script_short_b < 0 then
        self.script_short_b = 0
    end
    s[-2] = idiv(self.script_short_b + 1, 2)
    if s[-2] > 7 then
        s[-2] = 7
    end
    s[-2] = 7 - s[-2] & 7
    -- The pictures of the heart lie in 2 rows of 4, 32 pixels each.
    self.face_texture_a = ((s[-2] & 4) >> 2) * 32
    self.face_texture_b = (s[-2] & 3) * 32
    if self.script_short_b <= 0 then
        if self.object_b ~= 0 then
            local heart = s:with(self.object_b)
            heart:remove_self()
            heart = s:end_with()
        end
        self.object_b = 0
        -- One heart less: the harder attacks begin.
        self:spawn_sibling(part.attack, 1)
    else
        self:on_event(part.on_first_heart_hit, event.deflected)
        -- 14: he winces.
        if self.anim_id ~= 14 then
            self:set_anim(14)
            self:wait_anim_finished()
            self:set_anim(0)
        end
    end
end

-- Event 31 from ZHEART: the same for heart 2, with script_short_c, object_c and the other pair of pictures.
function part.on_second_heart_hit(self, s)
    s:reserve(2)
    if self.script_short_b >= 4 then
        s[-1] = 2
    else
        s[-1] = 1
    end
    local health_left = i32(self.script_short_c - s[-1])
    self.script_short_c = health_left
    if health_left <= 0 and self.script_short_b <= 0 then
        self:raise_event(event.killed)
    end
    if self.script_short_c < 0 then
        self.script_short_c = 0
    end
    s[-2] = idiv(self.script_short_c + 1, 2)
    if s[-2] > 7 then
        s[-2] = 7
    end
    s[-2] = 7 - s[-2] & 7
    self.face_texture_c = ((s[-2] & 4) >> 2) * 32
    self.face_texture_d = (s[-2] & 3) * 32
    if self.script_short_c <= 0 then
        if self.object_c ~= 0 then
            local heart = s:with(self.object_c)
            heart:remove_self()
            heart = s:end_with()
        end
        self.object_c = 0
        self:spawn_sibling(part.attack, 1)
    else
        self:on_event(part.on_second_heart_hit, event.script_31)
        if self.anim_id ~= 14 then
            self:set_anim(14)
            self:wait_anim_finished()
            self:set_anim(0)
        end
    end
end
