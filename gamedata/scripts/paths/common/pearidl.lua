-- Script PEARIDL (OBJ) of the item COMMON in PATHS.
-- A dancing pear (model PEARDNC in CITY1). When the player comes near or hurts it, a fighting pear PEAR1, which hangs
-- on it unseen, takes its place. The pear in the lava of SPORT2 (model PEARLAV) uses the script too: it walks its path,
-- and when it gets to the end of it undisturbed, pooplet opens the secret way to DESRTANT.
script("PEARIDL", "OBJ", function(self, s)
    -- Not visible before PEAR1 is loaded; the script peardnc of the group sees to that for all of them.
    self.hidden = 1
    self:join_group("PEARDNC", 0, "peardnc")
    -- object_a of the group: 1 = PEAR1 is there.
    if self.group.object_a ~= 0 then
        s:call(part.on_model_loaded)
    else
        self:on_event(part.on_model_loaded, event.model_loaded)
    end
end)

-- PEAR1 is there: the pear appears and dances until something disturbs it. Does not come back.
function part.on_model_loaded(self, s)
    -- object_a: the fighting pear that waits, hidden, for its turn.
    self.object_a = self:spawn_attached_actor("PEAR1", "", 48)
    self.object_a.hidden = 1
    self.hidden = 0
    -- script_short_c, bit 1: it was hit, bit 2: this is the pear in the lava.
    if game.find_actor_by_model("PEARLAV") ~= 0 then
        self.script_short_c = self.script_short_c | 2
        self:spawn("pooplet")
    end
    s:call(at("setupAI"))
    self.draw_depth_offset = 380
    -- Collides with floors (2), actors (4) and polygons of other models (128).
    self.collision_mask = 134
    -- Senses: sight 1, near 2, floor 8, turning 16, animation 65536, does not leave its floor 262144.
    self:set_sense_flags(327707)
    -- script_short_d: 1 = the change to the fighting pear has begun.
    self.script_short_d = 0
    self:turn_to_yaw(self.rot_y)
    self:on_event(part.on_hit, event.hit)
    self:on_event(part.on_player_near, event.player_near)
    self:on_event(part.on_player_near, event.killed)
    if self.param_c & 1 == 0 then
        -- It dances on its place, or on the platform below it. param_b: which dance.
        self:set_anim(self.param_b)
        while true do
            if self.ground_actor ~= 0 then
                self.object_b = self.ground_actor
                self.pos_x = game.approach(self.pos_x, self.object_b.pos_x, 2048)
                self.pos_y = game.approach(self.pos_y, self.object_b.pos_y, 2048)
                self.pos_z = game.approach(self.pos_z, self.object_b.pos_z, 2048)
            else
                self.pos_x = game.approach(self.pos_x, self.home_pos_x, 3924)
                self.pos_y = game.approach(self.pos_y, self.home_pos_y, 3924)
                self.pos_z = game.approach(self.pos_z, self.home_pos_z, 3924)
            end
            s:wait(4)
        end
    else
        -- param_c, bit 1: it follows its waypoints (DoIdle) and minds walls only while it walks (animation 11).
        self:spawn_sibling(at("DoIdle"))
        while true do
            if self.anim_id ~= 11 then
                self.collision_mask = self.collision_mask & -2
            else
                self.collision_mask = self.collision_mask | 1
            end
            if self.script_short_c & 2 == 0 then
                s:wait(4)
            else
                -- The pear in the lava keeps the draw distance at 8500 in every tick.
                game.draw_distance_target = 8500
                s:wait(1)
                game.draw_distance_target = 8500
                s:wait(1)
                game.draw_distance_target = 8500
                s:wait(1)
            end
        end
    end
end

-- Hurt: the fighting pear will begin with the animation of pain.
function part.on_hit(self, s)
    self.script_short_c = self.script_short_c | 1
    self:turn_to_player()
    s:call(part.on_player_near)
end

-- The player is near, or the pear was hit or killed: the fighting pear takes over and this one goes for good.
function part.on_player_near(self, s)
    local _
    local already_changed = self.script_short_d
    if already_changed ~= 0 then
        return s:ret(already_changed)
    end
    self.script_short_d = 1
    self:stop_script("control")
    self:remove_trigger(event.hit)
    self:remove_trigger(event.killed)
    self:remove_trigger(event.player_near)
    self:remove_trigger(event.model_loaded)
    if self.script_short_c & 2 == 0 then
        self:set_anim(0)
    else
        self:set_anim(1)
    end
    self.hidden = 1
    self.collision_mask = 0
    local fighting_pear = s:with(self.object_a)
    fighting_pear:detach_from_parent()
    _ = s:end_with()
    local state_bits = self.script_short_c
    local health = self.health
    fighting_pear = s:with(self.object_a)
    fighting_pear:spawn(part.start_fighting, state_bits, health)
    _ = s:end_with()
    self:set_respawn_delay(-1)
    self:remove_self()
    return s:ret(-1)
end

-- Runs on the fighting pear PEAR1. s[-2]: script_short_c of the dancing one, s[-1]: its health.
function part.start_fighting(self, s)
    s:reserve(2)
    self.hidden = 0
    self.health = s[-1]
    -- As if it had been idle; param_a = 0: it runs to the player and shoots (homein).
    self.script_short_a = 1
    self.param_a = 0
    self:turn_to_player()
    s:wait(4)
    self:set_sense_flags(65536)
    if s[-2] & 1 == 0 then
        s:wait(1)
        self:raise_event(event.player_near)
    else
        -- Animation 14: hit.
        self:set_anim(14)
        s:wait(1)
        self:wait_anim_finished()
        self:set_anim(0)
        self:raise_event(event.player_near)
    end
    -- walker sets its triggers only now, the event before it finds none of them.
    self:spawn("walker")
end
