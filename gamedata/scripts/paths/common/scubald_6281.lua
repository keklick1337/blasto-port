-- Script SCUBALD (OBJ) of the item COMMON in PATHS.
-- An alien diver on the shore (DESRTSWM). He shoots a few times at the player, then runs to waypoint 7 and jumps into
-- the water, where the swimming diver SCUBA takes his place. With param_a = 0 he is a common enemy on foot.
-- param_b, last digits (modulo 11): how many shots; 9 and 10 = he stays and shoots for ever.
script("SCUBALD", "OBJ", function(self, s)
    if self.param_a == 0 then
        self:spawn("walker")
        return
    end
    s:call(at("setupAI"))
    -- Kind 2048: a target that can be shot, but no enemy.
    self.collision_kind = 2048
    -- Black and translucent: the colour of the part of him that lies behind a water surface.
    self:set_tint(0, 0, 0, 1)
    self:on_event(part.on_hit, event.hit)
    self:on_event(part.on_killed, event.killed)
    self:on_event(part.on_hit, event.player_near)
    self:on_event(part.on_hit, event.sees_player)
    -- Collides with walls (1), floors (2) and actors (4).
    self.collision_mask = 7
    -- Senses: sight 1, near 2, turning 16, water 128, animation 65536.
    self:replace_sense_flags(65683)
    self:spawn_sibling(at("DoIdle"))
    -- script_short_c: 1 = he will jump and is not in the water yet.
    if math.abs(imod(self.param_b, 11)) < 9 then
        self.script_short_c = 1
        self:join_group("SCUBALD", 0, "scubald")
        -- object_a of the group: 1 = the model SCUBA is there.
        if self.group.object_a ~= 0 then
            s:call(part.on_model_loaded)
        else
            self:on_event(part.on_model_loaded, event.model_loaded)
        end
    end
end)

-- Death 2: plays the animation of dying and vanishes. Keeps the result of the script that calls it.
function part.on_killed(self, s)
    local previous_result = s.result
    self:remove_all_triggers()
    self:spawn("death", 2)
    return s:ret(previous_result)
end

-- Hit, or the player is near or in sight: shoots, then runs and jumps into the water.
function part.on_hit(self, s)
    -- s[-2]: the yaw to run to. s[-1]: shots still to fire.
    s:reserve(2)
    if game.scripts_blocked ~= 0 then
        return
    end
    -- script_short_a: 2 = he is fighting already.
    if self.script_short_a == 2 then
        return
    end
    self:remove_trigger(event.player_near)
    self:remove_trigger(event.sees_player)
    self:remove_trigger(event.hit)
    self:stop_script("control")
    s:set_script_name("control")
    self.script_short_a = 2
    s[-2] = self.rot_y
    self:set_turn_divisor(3)
    self:turn_to_player()
    s:wait(4)
    local shot_count = math.abs(imod(self.param_b, 11))
    s[-1] = shot_count
    if shot_count == 0 then
        s[-1] = 1
    end
    while s[-1] > 0 do
        if self.health > 0 then
            -- Keeps his direction for the first ticks of the shot (animation 12), then turns to the player again.
            self:turn_to_yaw(self.rot_y)
            self:set_anim(12)
            s:wait(5)
            self:turn_to_player()
            self:wait_anim_finished()
        else
            s[-1] = 0
        end
        if s[-1] < 9 then
            s[-1] = s[-1] - 1
        end
    end
    -- To waypoint 7, the place to jump from or to; without one, the way he looked at the start.
    if self:get_waypoint_id(7) ~= 0 then
        local waypoint_x = self:get_waypoint_x(7)
        local distance_x = i32(waypoint_x - self.pos_x)
        local waypoint_z = self:get_waypoint_z(7)
        s[-2] = self:angle_to(distance_x, waypoint_z - self.pos_z)
    end
    self:turn_to_yaw(s[-2])
    -- Written wrong in the original (the name is "scubaK"), but none of that name runs yet.
    self:stop_script("scubalk")
    -- Animation 7: the jump, 10: in the air.
    self:set_anim(7)
    self:wait_anim_finished()
    self:set_anim(10)
    self:on_event(part.on_entered_water, event.entered_water)
    game.debug_print("sx1")
    -- Sense 128: is he below the surface already?
    if self.sense_results & 128 == 0 then
        game.debug_print("sx2b")
        self:on_event(part.on_entered_water, event.entered_water)
    else
        game.debug_print("sx2a")
        s:call(part.on_entered_water)
    end
    game.debug_print("sx3")
    -- Two seconds to reach the water; on_entered_water stops this script by its name. Else he dies.
    s:set_script_name("scubaK")
    s:wait(60)
    game.debug_print("sx4")
    self.health = -1
    local death_result = -1
    s.result = death_result
    s:call(part.on_killed)
end

-- He is in the water: script_short_c = 0 lets part.on_model_loaded put the swimming diver in his place.
function part.on_entered_water(self, s)
    self:remove_trigger(event.entered_water, part.on_entered_water)
    self:stop_script("scubaK")
    game.debug_print("sca")
    local will_jump = self.script_short_c
    if will_jump ~= 0 then
        game.debug_print("scb")
        self:set_anim(10)
        self:wait_anim_finished()
        self.script_short_c = 0
        will_jump = 0
    end
    game.debug_print("scc")
    return s:ret(will_jump)
end

-- The model SCUBA is there: hangs a hidden swimming diver on him, waits for the jump and changes the two.
function part.on_model_loaded(self, s)
    local _
    -- object_a: the swimming diver.
    self.object_a = self:spawn_attached_actor("SCUBA", "", 97)
    self.object_a.hidden = 1
    game.debug_print("sc1")
    while self.script_short_c ~= 0 do
        s:wait(1)
    end
    game.debug_print("sc2")
    local fight_mode = self.param_a
    local fight_options = self.param_b
    local health = self.health
    local swimmer = s:with(self.object_a)
    swimmer:spawn_sibling(part.start_swimming, fight_mode, fight_options, health)
    _ = s:end_with()
    self.collision_kind = 0
    s:wait(1)
    self.object_a.hidden = 0
    self.hidden = 1
    game.debug_print("sc3")
    -- -1: the one on the shore never comes back.
    self:remove_self_with_respawn(-1)
    return s:ret(-1)
end

-- Runs on the swimming diver. s[-3], s[-2], s[-1]: param_a, param_b and health of the one on the shore.
function part.start_swimming(self, s)
    s:reserve(3)
    self:detach_from_parent()
    -- 2: it swims. 3501: tells SCUBA where it comes from.
    self.script_int_d = 2
    self.shot_code = 3501
    self.pos_y = self.pos_y + 300
    self.param_a = s[-3]
    -- Without the last digit, the number of shots; the tens are the height at which it swims (swim).
    self.param_b = s[-2] - imod(s[-2], 10)
    self:set_anim_now(0)
    self:spawn("SCUBA")
    s:wait(1)
    self.health = s[-1]
end
