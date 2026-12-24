-- Script ANTWIZM (OBJ) of the item DESERTA in PATHS.
-- The ant wizard of DESRTANT. He waits at his place; when babe 16 is brought to him he turns her into a chicken
-- ("BABANTM", "CHICKEM"). When he notices the player he shoots at him and teleports from point to point.
-- script_int_a: number of the shared value CHICKEN, script_int_d: his damage by touch, script_short_a: 1 = waits,
-- 2 = fights (later also a step of his way), script_short_b: step of his way, object_c: the babe, object_a: a shot.
script("ANTWIZM", "OBJ", function(self, s)
    s:reserve(1)
    s:call(at("setupAI"))
    self.flags = self.flags | 2 -- cannot be frozen or burnt to ashes
    self.script_int_d = self.damage
    self:replace_sense_flags(65555) -- 0x10013: sees the player, notices him near, turns, runs the animation
    self.collision_mask = 6 -- floors and actors
    self:spawn_sibling(part.no_nuke_from_afar)
    self:set_actor_flags(self:get_actor_flags() | 1) -- weak shots bounce off
    self:on_event(at("hit2"), event.hit)
    self:on_event(part.on_killed, event.killed)
    self:on_event(part.on_sees_player, event.sees_player)
    self:on_event(part.on_sees_player, event.player_near)
    self:on_event(part.on_deflected, event.deflected)
    self:turn_to_yaw(self.rot_y)
    self:set_anim(0)
    self.script_short_a = 1
    self.script_short_b = 0
    self.script_short_c = 0
    -- Holds him on his place. When he teleports home_pos changes too.
    while true do
        self.pos_x = self.home_pos_x
        self.pos_y = self.home_pos_y
        self.pos_z = self.home_pos_z
        s:wait(1)
    end
end)

-- A nuke does nothing to him (flag 0x20000) while the player is 8000 units away or more.
function part.no_nuke_from_afar(self, s)
    while true do
        if self.player_distance_squared >= 64000000 then
            self.flags = self.flags | 131072
        else
            self.flags = self.flags & -131073
        end
        s:wait(10)
    end
end

-- "BABANTM" raises this when the babe has arrived: the spell. s[-1]: his health, given back at the end, so nothing
-- hurts him meanwhile; s[-4], s[-3], s[-2]: middle of the babe; s[-7], s[-6], s[-5]: where the shot leaves.
function part.on_deflected(self, s)
    local _
    s:reserve(7)
    game.debug_print("antwiz", "castspell")
    s[-1] = self.health
    self:remove_trigger(event.sees_player, part.on_sees_player)
    self:remove_trigger(event.player_near, part.on_sees_player)
    s:wait(1)
    self:stop_script("control")
    s:set_script_name("control")
    self.script_short_a = 1
    local babe = game.find_actor_by_model("BABESPT")
    self.object_c = babe
    if babe == 0 then
        game.debug_print("Cast spell ", "without a BEBE!")
    else
        s[-4] = self.object_c.pos_x
        s[-3] = self.object_c.pos_y - idiv(self.object_c.height, 2) + self.object_c.bottom_offset
        s[-2] = self.object_c.pos_z
        local babe_subject = s:with(self.object_c)
        babe_subject:set_respawn_delay(-1)
        _ = s:end_with()
        self:turn_to_point(s[-4], s[-3], s[-2])
        self:set_turn_divisor(3)
        game.play_ant_wizard_voice(self.pos_x, self.pos_y, self.pos_z)
        self:set_anim(0)
        self:wait_anim_finished()
        self:set_anim(1)
        s:wait(15)
        game.play_ant_wizard_voice(self.pos_x, self.pos_y, self.pos_z)
        s:wait(20)
        self:wait_anim_finished()
        -- His second weapon, from above his head downwards.
        s[-7], s[-6], s[-5] = self:get_character_muzzle(1)
        s[-6] = s[-6] - 30
        local object_a_before = self.object_a
        local weapon = self:get_character_weapon(1)
        self.object_a = self:fire_shot_from_bone_offset(self.shot_parameter, weapon, s[-7], s[-6], s[-5])
        self.object_a.vel_y = 380
        self.object_a = object_a_before
        self:spawn(part.transform_babe, s[-4], s[-3], s[-2])
        s:wait(1)
        self:wait_anim_finished()
    end
    self.health = s[-1]
    self:set_anim(0)
    self.script_short_a = 1
    self:spawn_sibling(part.on_sees_player)
end

-- Three flashes (billboard 8) in red, violet and yellow at the babe, then CHICKEN calls the chicken ("CHICKEM").
-- s[-4], s[-3], s[-2]: the place, s[-1]: the billboard.
function part.transform_babe(self, s)
    s:reserve(4)
    s:wait(10)
    self:play_sound(game.get_main_sound_bank(), 7)
    s[-1] = self:create_billboard(8, s[-4], s[-3], s[-2], 0)
    game.set_billboard_size(s[-1], 100)
    game.set_billboard_color(s[-1], 200, 80, 80)
    s:wait(10)
    s[-1] = self:create_billboard(8, s[-4], s[-3], s[-2], 0)
    game.set_billboard_size(s[-1], 100)
    game.set_billboard_color(s[-1], 200, 80, 200)
    s:wait(10)
    self:play_sound(game.get_main_sound_bank(), 7)
    s[-1] = self:create_billboard(8, s[-4], s[-3], s[-2], 0)
    game.set_billboard_size(s[-1], 100)
    game.set_billboard_color(s[-1], 200, 200, 80)
    s:wait(10)
    self:create_shared_value("CHICKEN", self.script_int_a, 1)
end

-- He notices the player, or the spell is done: the fight. It never ends by itself.
-- s[-6] and s[-5]: the animations of drawing and shooting, s[-4]: 1 = there are points to teleport to,
-- s[-3], s[-2], s[-1]: where the shots leave.
function part.on_sees_player(self, s)
    local _
    s:reserve(6)
    game.debug_print("antwiz", "chase", 3 & self.sense_results, self.script_short_a)
    if self.script_short_a == 2 then
        return
    end
    game.debug_print("antwiz", "chase1", 3 & self.sense_results, self.script_short_a)
    -- Not while the player is invisible.
    while game.invisible ~= 0 and self.sense_results & 3 ~= 0 or game.scripts_blocked ~= 0 do
        self.sense_results = self.sense_results & -4
        s:wait(1)
    end
    game.debug_print("antwiz", "chase2", 3 & self.sense_results)
    self:stop_script("control")
    s:set_script_name("control")
    self.script_short_a = 2
    self:remove_trigger(event.sees_player, part.on_sees_player)
    self:remove_trigger(event.player_near, part.on_sees_player)
    self:remove_trigger(event.deflected, part.on_deflected)
    self:spawn("health", 0, self.health) -- the bar with the health of a boss
    game.debug_print("antwiz1")
    s:wait(1)
    game.debug_print("antwiz2")
    s[-6] = 5
    s[-5] = 12
    self:set_turn_divisor(4)
    self:turn_to_player()
    s:wait(6)
    game.debug_print("antwiz3")
    -- The steps of his way with action 252 are the points; 8 = no such step.
    if self:find_waypoint_with_action(self.script_short_b, 252) ~= 8 then
        s[-4] = 1
    else
        s[-4] = 0
    end
    while true do
        -- Here he can be hit: an enemy (2) that others run into (4) and that hurts.
        self.collision_kind = 2
        self.collision_mask = self.collision_mask | 4
        self.damage = self.script_int_d
        if game.random(3) == 1 then
            game.play_ant_wizard_voice(self.pos_x, self.pos_y, self.pos_z)
        end
        self:set_anim(s[-6])
        self:wait_anim_finished()
        self:restart_anim(s[-5])
        s[-3], s[-2], s[-1] = self:get_character_muzzle(0)
        s:wait(37)
        -- Three shots: straight on, then 6 degrees (70) to each side; the scales 5000 and 7500 of 4096 make the
        -- second and third faster.
        local weapon = self:get_character_weapon(1)
        self.object_a = self:fire_shot_from_bone_offset(self.shot_parameter, weapon, s[-3], s[-2], s[-1])
        s:wait(4)
        weapon = self:get_character_weapon(0)
        self.object_a = self:fire_shot_from_bone_offset(self.shot_parameter, weapon, s[-3], s[-2], s[-1])
        _, self.object_a.vel_x, self.object_a.vel_y, self.object_a.vel_z = self:rotate_vector(0, 70, 0, self.object_a.vel_x, self.object_a.vel_y, self.object_a.vel_z, 5000)
        s:wait(4)
        weapon = self:get_character_weapon(0)
        self.object_a = self:fire_shot_from_bone_offset(self.shot_parameter, weapon, s[-3], s[-2], s[-1])
        _, self.object_a.vel_x, self.object_a.vel_y, self.object_a.vel_z = self:rotate_vector(0, -70, 0, self.object_a.vel_x, self.object_a.vel_y, self.object_a.vel_z, 7500)
        -- With 1800 health or less he leaves out the pauses.
        if self.health > 1800 then
            s:wait(18)
        end
        -- From here until the next round nothing hits him and he hurts nobody.
        self:set_anim(1)
        self.damage = 0
        self.collision_kind = 0
        self.collision_mask = self.collision_mask & -5
        if s[-4] ~= 0 then
            if self.health > 1800 then
                s:wait(20)
            end
            self:spawn("tportgo")
            self:wait_anim_finished()
            -- The next step with action 252; behind the last one from the beginning. script_short_a is only borrowed.
            local next_step = self:find_waypoint_with_action(self.script_short_b, 252)
            self.script_short_a = next_step
            if next_step == 8 then
                self.script_short_a = self:find_waypoint_with_action(0, 252)
            end
            self.script_short_b = self.script_short_a
            local step_x = self:get_waypoint_x(self.script_short_b)
            self.pos_x = step_x
            self.home_pos_x = step_x
            local step_y = self:get_waypoint_y(self.script_short_b)
            self.pos_y = step_y
            self.home_pos_y = step_y
            local step_z = self:get_waypoint_z(self.script_short_b)
            self.pos_z = step_z
            self.home_pos_z = step_z
            self:spawn("tportin", 1)
            -- Weak, he goes on from a random step, otherwise from the next one.
            if self.health <= 1800 then
                self.script_short_b = game.random(8)
            else
                self.script_short_b = self.script_short_b + 1
            end
            if self.script_short_b <= 7 then
                self:wait_anim_finished()
            else
                self.script_short_b = 0
            end
        end
    end
end

-- Far below 0 health he breaks to pieces (6), otherwise he falls dead (2).
function part.on_killed(self, s)
    if -100 < self.health then
        self:spawn("death", 2)
    else
        self:spawn("death", 6)
    end
end
