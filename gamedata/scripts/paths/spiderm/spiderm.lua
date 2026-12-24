-- Script SPIDERM (OBJ) of the item SPIDERM in PATHS.
-- A large spider, a boss that lays small ones (script SPIDERS). While the player is away from its place it walks from
-- waypoint to waypoint, stops, opens its armour and lays; when he comes near it goes home and shoots. In between it
-- charges at him. No other script starts it and the character list has no SPIDERM: it looks left out of the game.
-- script_int_a: full health + 1. script_int_b: 1 while a small spider is being laid.
-- script_int_c: seconds between two charges, from the placement, 0 = none. object_a: the player.
-- script_short_a: what it does, 2 guards its home, 4 walks and lays. script_short_b: the waypoint it goes to, 0 to 6.
-- script_short_c: how many small spiders are alive. object_b: the last one it laid.
script("SPIDERM", "OBJ", function(self, s)
    self:set_anim(10)
    s:call(at("setupAI"))
    -- 0x2000: a kind of its own; what it is for is not known.
    self.collision_kind = 8192
    self.collision_mask = 4
    -- 0x10013: sees the player (1), player near (2), turns to its target (0x10), runs its animation (0x10000).
    self:replace_sense_flags(65555)
    -- 0x20000: stays when the player is far away.
    self:set_sense_flags(131072)
    self.gravity = 0
    -- The camera goes higher and farther back for the fight.
    game.set_camera_offsets(180, 0, -1200, 0, -1500)
    self:on_event(part.on_too_far, event.too_far)
    self:on_event(part.on_killed, event.killed)
    self:on_event(part.open_door, event.removed)
    self.script_int_a = self.health + 1
    self.script_int_b = 0
    self.object_a = game.player
    self.script_short_b = 0
    self:set_anim(10)
    self:wait_anim_finished()
    self:set_anim(0)
    s:call(part.start_fight)
end)

-- Goes to its home, the place of waypoint 7 if there is one, and starts all that runs side by side from then on.
function part.start_fight(self, s)
    s:call(part.close_armour)
    self:set_anim(11)
    if self:get_waypoint_id_of(7) ~= 0 then
        -- To waypoint 7 within 60 frames.
        s:push(7, 60)
        s:call(at("towp"), 2)
        self.home_pos_x = self:get_waypoint_x(7)
        self.home_pos_y = self:get_waypoint_y(7)
        self.home_pos_z = self:get_waypoint_z(7)
    end
    self:turn_to_player()
    self:spawn_sibling(part.patrol_and_lay)
    -- A shot with weapon 0 every 100 frames, while script_short_a is 2.
    self:spawn_sibling(at("shoott"), 100, 0)
    local charge_pause = self.script_int_c
    if charge_pause ~= 0 then
        -- 30 frames are a second.
        charge_pause = i32(self.script_int_c * 30)
        self:spawn_sibling(part.charge, charge_pause)
    end
    self:spawn_sibling(part.drift_home)
    return s:ret(charge_pause)
end

-- Pulls it back to its home very slowly, by 1/3000 of the way in each frame.
function part.drift_home(self, s)
    while true do
        self.pos_x = game.approach(self.pos_x, self.home_pos_x, 3000)
        self.pos_y = game.approach(self.pos_y, self.home_pos_y, 3000)
        self.pos_z = game.approach(self.pos_z, self.home_pos_z, 3000)
        s:wait(1)
    end
end

-- Hit while its armour is open: the pictures of its two eyes or halves (face_texture a, b and c, d) go on by one step
-- in turns, the less health the further. s[-1]: the step, 0 unhurt to 7.
function part.show_damage(self, s)
    s:reserve(1)
    if self.script_int_a > self.health then
        s[-1] = 7 - idiv(self.health * 8, self.script_int_a) & 7
        -- The pictures lie in a square of 2 by 2, 32 pixels each. Even steps change the one pair, odd ones the other.
        if s[-1] & 1 == 0 then
            s[-1] = idiv(s[-1], 2)
            self.face_texture_c = ((s[-1] & 2) >> 1) * 32
            self.face_texture_d = (s[-1] & 1) * 32
        else
            s[-1] = idiv(s[-1], 2)
            self.face_texture_a = ((s[-1] & 2) >> 1) * 32
            self.face_texture_b = (s[-1] & 1) * 32
        end
    end
    self:on_event(part.show_damage, event.hit)
end

-- Runs beside guard_home: once the player is farther than 3000 (squared: 9000000) from its home it walks and lays.
function part.wait_until_player_far(self, s)
    self:stop_script("check")
    s:set_script_name("check")
    while 9000000 >= self:home_distance_squared_to_point(self.object_a.pos_x, self.object_a.pos_y, self.object_a.pos_z) do
        s:wait(4)
    end
    self:spawn_sibling(part.patrol_and_lay)
end

-- The player is near: armour closed, back to waypoint 7, and a shot every half second.
-- s[-3], s[-2], s[-1]: where the shots leave, relative to the spider.
function part.guard_home(self, s)
    s:reserve(3)
    self:stop_script("control")
    s:set_script_name("control")
    self.script_short_a = 2
    self:spawn_sibling(part.wait_until_player_far)
    s:call(part.close_armour)
    if self:get_waypoint_id_of(7) ~= 0 then
        -- Walks sideways: animation 9 to smaller x, 8 to larger.
        local own_x = self.pos_x
        if own_x >= self:get_waypoint_x(7) then
            self:set_anim(9)
        else
            self:set_anim(8)
        end
        s:push(7, 30)
        s:call(at("towp"), 2)
    end
    s[-3], s[-2], s[-1] = self:get_character_muzzle(0)
    while true do
        local weapon = self:get_character_weapon(0)
        self:fire_shot_from_bone_offset(self.shot_parameter, weapon, s[-3], s[-2], s[-1])
        s:wait(15)
    end
end

-- Runs beside patrol_and_lay: once the player is within 3000 of its home it goes there to guard it.
function part.wait_until_player_near(self, s)
    self:stop_script("check")
    s:set_script_name("check")
    while 9000000 < self:home_distance_squared_to_point(self.object_a.pos_x, self.object_a.pos_y, self.object_a.pos_z) do
        s:wait(4)
    end
    self:spawn_sibling(part.guard_home)
end

-- The player is far away: goes to the next waypoint with closed armour, opens it there and lays a small spider. That is
-- when it can be hurt. s[-2]: times the animation is still to be played before it lays, s[-1] is not used.
function part.patrol_and_lay(self, s)
    s:reserve(2)
    self:stop_script("control")
    s:set_script_name("control")
    self.script_short_a = 4
    self:spawn_sibling(part.wait_until_player_near)
    while true do
        s:call(part.close_armour)
        local own_x = self.pos_x
        if own_x >= self:get_waypoint_x(self.script_short_b) then
            self:set_anim(9)
        else
            self:set_anim(8)
        end
        if self:get_waypoint_id_of(self.script_short_b) ~= 0 then
            s:push(self.script_short_b, 60)
            s:call(at("towp"), 2)
        end
        -- An index from 8 up gives the action of the waypoint; 2 = the last one of the way, begin again.
        if self:get_waypoint_id_of(self.script_short_b + 8) == 2 then
            self.script_short_b = -1
        end
        self.script_short_b = self.script_short_b + 1
        if self.script_short_b > 6 then
            self.script_short_b = 0
        end
        s:call(part.open_armour)
        s[-2] = 1
        -- With three small spiders alive it lays none, and stays open.
        while s[-2] > 0 or self.script_short_c >= 3 do
            self:restart_anim(0)
            self:wait_anim_finished()
            s:wait(1)
            if s[-2] > 0 then
                s[-2] = s[-2] - 1
            end
        end
        self.script_int_b = 1
        s:wait(1)
        self:on_event(part.lay_spider, event.model_loaded)
        self:request_model("SPIDERS", 0)
        while self.script_int_b ~= 0 do
            s:wait(2)
        end
    end
end

-- The model of the small spider is there: it comes out.
function part.lay_spider(self, s)
    s:set_script_name("lay")
    if game.scripts_blocked == 0 then
        self.object_b = self:spawn_actor("SPIDERS", "SPIDERS")
        self.script_short_c = self.script_short_c + 1
    end
    self.script_int_b = 0
end

-- Nobody is near: gone, the camera goes back to its usual place.
function part.on_too_far(self, s)
    game.reset_camera_offsets()
    self:remove_self()
end

-- Dead. The script death has nothing for manner 12: the spider is gone at once.
function part.on_killed(self, s)
    self:spawn("death", 12)
end

-- Gone for good: the shared value SPIDOOR 0 becomes 2, which should open a door; no script of the game reads it.
-- s[-1]: the value, for the output only.
function part.open_door(self, s)
    local _
    s:reserve(1)
    game.reset_camera_offsets()
    s[-1] = -1
    _, s[-1] = self:get_shared_value("SPIDOOR", 0)
    game.debug_print("spidoor sp1", s[-1])
    local exists
    exists, s[-1] = self:get_shared_value("SPIDOOR", 0)
    if exists ~= 0 then
        self:set_shared_value("SPIDOOR", 0, 2)
    else
        self:create_shared_value("SPIDOOR", 0, 2)
    end
    _, s[-1] = self:get_shared_value("SPIDOOR", 0)
    game.debug_print("spidoor sp2", s[-1])
end

-- Charges at the player again and again: runs to where he stands now, fires three shots, goes on as before.
-- s[-6]: frames between two charges. s[-5], s[-4]: x and z of the place it runs to.
-- s[-3], s[-2], s[-1]: where the shots leave, relative to the spider.
function part.charge(self, s)
    s:reserve(6)
    s:set_script_name("charge")
    if game.scripts_blocked ~= 0 then
        return
    end
    s[-3], s[-2], s[-1] = self:get_character_muzzle(0)
    s:call(part.close_armour)
    while true do
        s:wait(s[-6])
        -- Not while it lays.
        while self.script_int_b ~= 0 do
            s:wait(2)
        end
        self:pause_script("shoott")
        self:stop_script("check")
        self:stop_script("control")
        self:push_anim()
        self:push_turn_target()
        self:turn_to_player()
        s[-5] = game.get_player_x()
        s[-4] = game.get_player_z()
        -- Runs until 2500 (squared: 6250000) are left.
        if 6250000 < self.player_distance_squared then
            local kept_speed = self.forward_speed
            self.forward_speed = 120
            self:set_anim(16)
            s:hold(kept_speed)
            while 6250000 < self:distance_squared_to_point(s[-5], self.pos_y, s[-4]) do
                s:wait(2)
            end
            self.forward_speed = s:take()
        end
        self:turn_to_player()
        local weapon = self:get_character_weapon(0)
        self:fire_shot_from_bone_offset(self.shot_parameter, weapon, s[-3], s[-2], s[-1])
        s:wait(10)
        weapon = self:get_character_weapon(0)
        self:fire_shot_from_bone_offset(self.shot_parameter, weapon, s[-3], s[-2], s[-1])
        s:wait(10)
        weapon = self:get_character_weapon(0)
        self:fire_shot_from_bone_offset(self.shot_parameter, weapon, s[-3], s[-2], s[-1])
        s:wait(10)
        self:pop_turn_target()
        self:pop_anim()
        self:resume_script("shoott")
        -- Back to what it did before.
        if self.script_short_a ~= 4 then
            self:spawn_sibling(part.guard_home)
        else
            self:spawn_sibling(part.patrol_and_lay)
        end
    end
end

-- From now on hits do nothing: weak shots bounce off (flag 1, script hit2) and it flashes white at the first one.
function part.close_armour(self, s)
    self:remove_trigger(event.hit, at("hit"))
    self:remove_trigger(event.hit, part.show_damage)
    self:on_event(at("hit2"), event.hit)
    self:on_event(part.flash_on_hit, event.hit)
    local flags = self:get_actor_flags() | 1
    self:set_actor_flags(flags)
    return s:ret(flags)
end

-- From now on it can be hurt (script hit), and show_damage shows how much.
function part.open_armour(self, s)
    self:remove_trigger(event.hit, at("hit2"))
    self:remove_trigger(event.hit, part.flash_on_hit)
    self:on_event(at("hit"), event.hit)
    self:on_event(part.show_damage, event.hit)
    local flags = -2 & self:get_actor_flags()
    self:set_actor_flags(flags)
    return s:ret(flags)
end

-- Hit while its armour is closed: white for one frame, then the tint is the dark green of water again. Only the first
-- hit after the armour closed does this: the trigger is not set again.
function part.flash_on_hit(self, s)
    local kept_water_y = self.water_y
    self:set_tint(255, 255, 255, 0)
    -- The tint is the colour of what is below the water, so the water is put high above it for this frame.
    self.water_y = -16777000
    s:hold(kept_water_y)
    s:wait(1)
    self:set_tint(0, 50, 0, 0)
    self.water_y = s:take()
end
