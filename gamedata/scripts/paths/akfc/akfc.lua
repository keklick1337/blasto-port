-- Script AKFC (OBJ) of the item AKFC in PATHS.
-- The sheik of DESERT1, the boss of the desert, who rides a giant chicken (KFC). "ARABKFC" starts this when the player
-- comes to his door. First the cut scene, then the fight; when he is dead his door opens (shared value ARABDOR).
-- mount: the chicken; object_a: a shot or the player; script_short_a: 2 = fights; script_short_b: step of his way.
-- Shared value ARABGO: 1 = the scene was played, a new try begins with the fight.
script("AKFC", "OBJ", function(self, s)
    self.collision_mask = 1 -- walls only
    self.gravity = 0
    self:replace_sense_flags(196637) -- 0x3001D: sight, reach, floor, turning, animation, stays when far away
    if self.param_a == 0 then
        self.param_a = 9
    end
    self.hidden = 1
    self:on_event(part.mount_chicken, event.model_loaded)
    self:set_anim(0)
    self:request_model("KFC", 0)
end)

-- A hidden egg hangs on him, only so that the model stays loaded for the shots. object_a is given back afterwards.
function part.keep_egg_model(self, s)
    local object_a_before = self.object_a
    self.object_a = self:spawn_attached_actor("KFCEGG", "nothing", 6776677) -- the number is the letters "egg"
    self.object_a.hidden = 1
    self.object_a = object_a_before
end

-- The chicken is loaded. s[-1]: ARABGO, not used.
function part.mount_chicken(self, s)
    local found
    s:reserve(1)
    self.mount = self:spawn_actor("KFC", "KFCMAIN")
    self.mount.hidden = 1
    self.script_int_a = 0
    self:on_event(part.on_too_far, event.too_far)
    found, s[-1] = self:get_shared_value("ARABGO", 0)
    if found == 0 then
        s:call(part.appear)
    else
        s:call(part.start_fight)
    end
end

-- Holds him at the height s[-1] for good.
function part.keep_height(self, s)
    s:reserve(1)
    while true do
        self.pos_y = s[-1]
        s:wait(1)
    end
end

-- The first time: he appears with his chicken and the cut scene begins. Its end raises script_33, and the fight starts.
function part.appear(self, s)
    game.debug_print("appear")
    s:call(at("setupAI"))
    self.gravity = 0
    s:wait(1)
    self:spawn_sibling(part.keep_height, self.pos_y)
    self.hidden = 0
    self.mount.hidden = 0
    game.debug_print("start up", "post_die trig")
    self:on_event(part.on_removed, event.removed)
    self:on_event(part.start_fight, event.script_33)
    s:call(part.play_scene)
    local result = s.result
    return s:ret(result)
end

function part.play_scene(self, s)
    game.debug_print("chase")
    self.object_a = game.player
    local result = game.player
    self:spawn_sibling(part.chkshot)
    -- Cut scene 3; the sheik is its actor number 2.
    self:spawn_sibling(at("CANSTRT"), 3, 2, 0)
    return s:ret(result)
end

-- Runs beside the scene. Flag 0x8000 of the player keeps the guns of enemies from firing near him; it is taken away
-- while the sheik does animation 12 (the shot) and given back when he has finished it. s[-1]: 1 = he has begun it.
-- object_b is borrowed for the player and given back in every frame.
function part.chkshot(self, s)
    s:reserve(1)
    s[-1] = 0
    s:set_script_name("chkshot")
    while true do
        local object_b_before = self.object_b
        self.object_b = game.player
        local not_shooting = self.anim_id ~= 12
        s:hold(object_b_before)
        if not not_shooting then
            self.object_b.flags = self.object_b.flags & -32769
            s[-1] = 1
        elseif s[-1] ~= 0 then
            break
        end
        self.object_b = s:take()
        s:wait(1)
    end
    self.object_b.flags = self.object_b.flags | 32768
    self.object_b = s:take()
end

-- After the scene, or at once when it was played before. s[-1]: ARABGO, not used.
function part.start_fight(self, s)
    local found
    s:reserve(1)
    game.debug_print("start ", "attack")
    s:wait(1)
    self.hidden = 0
    self:stop_script("chkshot")
    self.mount.hidden = 0
    game.controls_locked = 0
    self.flags = self.flags | 2 -- cannot be frozen or burnt to ashes
    self:on_event(part.keep_egg_model, event.model_loaded)
    self:request_model("KFCEGG", 1)
    self.collision_mask = self.collision_mask | 4 -- other actors stop him
    self:on_event(part.on_killed, event.killed)
    self:on_event(part.on_too_far, event.too_far)
    self:spawn("health", 0, self.health) -- the bar with the health of a boss
    self:set_actor_flags(self:get_actor_flags() | 1) -- weak shots bounce off
    self:on_event(at("hit2"), event.hit)
    found, s[-1] = self:get_shared_value("ARABGO", 0)
    local first_time = b2i(found == 0)
    if first_time ~= 0 then
        self:create_shared_value("ARABGO", 0, 1)
    end
    self:spawn_sibling(part.fight)
    return s:ret(first_time)
end

function part.on_too_far(self, s)
    local _
    if self.mount ~= 0 then
        local chicken = s:with(self.mount)
        chicken:remove_self()
        _ = s:end_with()
        self.mount = 0
    end
    self:remove_self()
end

-- He dies, the chicken with him (event 2 = killed), and he fires all he has left into the air.
function part.on_killed(self, s)
    local _
    self:spawn("death", 14)
    self.collision_kind = 0
    self.object_a = game.player
    if self.mount ~= 0 then
        local chicken = s:with(self.mount)
        chicken:raise_event(2)
        _ = s:end_with()
        self.mount = 0
    end
    s:call(part.fire_last_shots)
end

-- Eight shots to all sides. A number of a shot is the shot in the lowest byte and its colour above: 0x8C5000, orange.
-- s[-2]: shot 20, a spark; s[-1]: shot 25, a fire grenade.
function part.fire_last_shots(self, s)
    s:reserve(2)
    s[-2] = -1940914156 -- 0x8C500014
    s[-1] = -1940914151 -- 0x8C500019
    self:turn_to_player()
    s:wait(8)
    -- Arguments: shot, x, y, z of the start, turn to the side, speed (4096 = as usual, also upwards).
    s:push(s[-2], -800, -600, 300, 100, 4096)
    s:call(part.fire_to_side, 6)
    s:push(s[-1], 800, -1200, 300, 200, 5000)
    s:call(part.fire_to_side, 6)
    s:wait(4)
    s:push(s[-1], -800, -1200, 300, 350, 9000)
    s:call(part.fire_to_side, 6)
    s:wait(4)
    s:push(s[-2], -300, -600, 300, 0, 4096)
    s:call(part.fire_to_side, 6)
    s:push(s[-1], 800, -1200, 300, -200, 5500)
    s:call(part.fire_to_side, 6)
    s:wait(4)
    s:push(s[-1], -800, -1200, 300, -350, 10000)
    s:call(part.fire_to_side, 6)
    s:wait(4)
    s:push(s[-2], -800, -600, 300, -100, 4096)
    s:call(part.fire_to_side, 6)
    s:push(s[-1], 800, -1200, 300, 0, 5500)
    s:call(part.fire_to_side, 6)
    local result = s.result
    return s:ret(result)
end

-- One shot. s[-6]: the shot, s[-5], s[-4], s[-3]: where it starts, relative to him, s[-2]: turn to the side in
-- 4096ths, s[-1]: factor for its speed up or down, 4096 = 1.0. object_a is given back afterwards.
function part.fire_to_side(self, s)
    local _
    s:reserve(6)
    local object_a_before = self.object_a
    self.object_a = self:fire_shot_from_bone_offset(0, s[-6], s[-5], s[-4], s[-3])
    _, self.object_a.vel_x, self.object_a.vel_y, self.object_a.vel_z = self:rotate_vector(0, s[-2], 0, self.object_a.vel_x, self.object_a.vel_y, self.object_a.vel_z)
    local shot_vel_y = idiv(i32(self.object_a.vel_y * s[-1]), 4096)
    self.object_a.vel_y = shot_vel_y
    self.object_a = object_a_before
    self:spawn_sibling(part.say_line)
    return s:ret(shot_vel_y)
end

-- Blasto says line 77 as soon as he can. Each of the last shots starts this.
function part.say_line(self, s)
    while game.play_event_line(77, game.get_player_yaw()) == -1 do
        s:wait(2)
    end
end

-- He is gone for good: ARABDOR opens his door.
function part.on_removed(self, s)
    local _
    game.debug_print("post die")
    self:create_shared_value("ARABDOR", 0, 1)
    s:wait(2)
    if self.mount ~= 0 then
        local chicken = s:with(self.mount)
        chicken:raise_event(2)
        _ = s:end_with()
        self.mount = 0
    end
end

-- The fight: he rides to the next point, turns to the player, fires one kind of shot, then another, and so on.
-- s[-7]: 1 = he has a way (steps with action 252), s[-6]: distance to the point, s[-5] and s[-3]: how many first shots
-- and which, s[-4] and s[-2]: the same for the second, s[-1]: 1 = he is weak, not used, s[-8]: not used.
function part.fight(self, s)
    s:reserve(8)
    -- Not when the player is invisible.
    if game.invisible ~= 0 and self.sense_results & 3 ~= 0 or game.scripts_blocked ~= 0 then
        self.sense_results = self.sense_results & -4
        return
    end
    self:stop_script("control")
    s:set_script_name("control")
    self.script_short_a = 2
    s:wait(1)
    self:set_turn_divisor(3)
    self:turn_to_player()
    self.script_short_b = 0
    -- 8 = no step has this action.
    if self:find_waypoint_with_action(self.script_short_b, 252) ~= 8 then
        s[-7] = 1
    else
        s[-7] = 0
    end
    while true do
        -- The numbers are again the colour 0x8C5000 and the shot: 13 a fireball, 20 a spark, 25 a fire grenade.
        if self.health <= 8000 then
            s[-1] = 1
            s[-5] = 1
            s[-3] = -1940914163 -- 13
            s[-4] = 2
            s[-2] = -1940914151 -- 25
        else
            s[-1] = 0
            s[-5] = 3
            s[-3] = -1940914156 -- 20
            s[-4] = 1
            s[-2] = -1940914163 -- 13
        end
        if s[-7] ~= 0 then
            self.script_short_b = self:find_waypoint_with_action(self.script_short_b, 252)
            if self.script_short_b == 8 then
                self.script_short_b = self:find_waypoint_with_action(0, 252)
            end
            self:turn_to_waypoint(self.script_short_b)
            self:set_anim(16) -- running
            s[-6] = self:distance_squared_to_waypoint(self.script_short_b)
            self:spawn_sibling(part.drop_egg, 40)
            self:wait_near_waypoint(self.script_short_b, s[-6])
            self.script_short_b = self.script_short_b + 1
            if self.script_short_b > 7 then
                self.script_short_b = 0
            end
        end
        self:turn_to_player()
        self:set_anim(0)
        s:wait(10)
        self:set_anim(9)
        self:wait_anim_finished()
        -- The first shots, straight on.
        while true do
            local shots_left = b2i(s[-5] > 0)
            s[-5] = s[-5] - 1
            if shots_left == 0 then
                break
            end
            self:restart_anim(13)
            s:wait(3)
            self:fire_shot_from_bone_offset(0, s[-3], 0, -600, 300)
            self:wait_anim_finished()
            s:wait(1)
        end
        self:set_anim(8)
        self:wait_anim_finished()
        s:wait(1)
        self:set_anim(8)
        self:wait_anim_finished()
        -- The second ones: turned by 700 (about 61 degrees), with two of them one to each side; the last one, or the
        -- only one, goes up or down twice as fast.
        while true do
            local shots_left = b2i(s[-4] > 0)
            s[-4] = s[-4] - 1
            if shots_left == 0 then
                break
            end
            self:restart_anim(13)
            s:wait(3)
            self.object_a = self:fire_shot_from_bone_offset(0, s[-2], 0, -600, 300)
            self.object_a.rot_y = self.rot_y - 700 + i32(s[-4] * 1400) & 4095
            self.object_a.vel_y = self.object_a.vel_y + i32(self.object_a.vel_y * i32(1 - s[-4]))
            self:wait_anim_finished()
            s:wait(1)
        end
        s:wait(1)
    end
end

-- Lays an egg (shot 22) behind him after s[-1] frames.
function part.drop_egg(self, s)
    s:reserve(1)
    s:wait(s[-1])
    self:fire_shot_from_bone_offset(0, 22, 0, -300, -300)
end
