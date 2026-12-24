-- Script TRISND (OBJ) of the item COMMON in DYLAN.
-- An invisible trigger for sound: Blasto says a line, a babe calls, or the music changes. It can also set and clear
-- flags of the level like TRIGOBJ. From the placement:
--   script_int_a  what it does (see on_used), and in the thousands the side for watch_side
--   script_int_b  number of a switch that makes the trigger go away, 0 = none
--   script_int_c  1000 or more: works by distance and side (watch_side), else by touch; for action 600 the babe
--   script_int_d  0, 3 = sets removed_flag and is gone; 1, 2 = sets removed_flag, clears required_flag; else nothing
--   param_b       size of the box, or the distance for watch_side
--   param_c       number of the line
script("TRISND", "OBJ", function(self, s)
    self.collision_kind = 32 -- like a pickup: who touches it uses it
    self.collision_mask = 0
    self.no_object_collision = 1
    self.drag_x = 0
    self.drag_y = 0
    self.drag_z = 0
    self.gravity = 0
    -- By touch: param_b times as big as the model.
    if self.param_b ~= 0 and self.script_int_c < 1000 then
        self.width = self.width * self.param_b
        self.height = self.height * self.param_b
        self.bottom_offset = self.bottom_offset * self.param_b
        self.depth = self.depth * self.param_b
        local scale = i32(4096 * self.param_b)
        self.scale_x = scale
        self.scale_y = scale
        self.scale_z = scale
    end
    self.pos_y = self.pos_y - idiv(self.height, 2)
    if game.unknown_128 == 0 then
        self.hidden = 1
    end
    if self.script_int_c <= 999 then
        self:on_event(part.on_used, event.used)
    else
        self:spawn_sibling(part.watch_side)
    end
    if self.script_int_b ~= 0 then
        s:call(part.check_switch)
    end
end)

-- Does what the trigger is for. Runs when the player touches the box; watch_side calls it as a subroutine.
-- By touch: what could not be said now is tried again after half a second; what was said comes only once.
function part.on_used(self, s)
    -- s[-5]: what the speech command gave, -1 = not now; s[-4]: 1 = finish removes the trigger;
    -- s[-3]: script_int_c without the 1000, not used; s[-2]: the action; s[-1]: angle to the player's view
    s:reserve(5)
    if self.script_int_c <= 999 then
        s[-3] = self.script_int_c
    else
        s[-3] = self.script_int_c - 1000
    end
    s[-2] = imod(self.script_int_a, 1000)
    s[-4] = 0
    local action = s[-2]
    if action ~= 600 then
        if action == 0 then
            -- 0: Blasto says line param_c, but only when he looks the way the trigger does.
            s[-5] = game.play_event_line(self.param_c, self.rot_y)
            local try_again = b2i(s[-5] == -1 and self.script_int_c < 1000)
            if try_again ~= 0 then
                s.result = try_again
                s:wait(15)
                try_again = s.result
                self:on_event(part.on_used, event.used)
                return s:ret(try_again)
            end
        elseif action ~= 1 then
            -- The music can be changed again after two seconds; these do not touch the flags.
            if action == 100 then
                game.start_music(0)
                s.result = action
                s:wait(60)
                action = s.result
                self:on_event(part.on_used, event.used)
                return s:ret(action)
            end
            if action == 101 then
                game.fade_out_music()
                s.result = action
                s:wait(60)
                action = s.result
                self:on_event(part.on_used, event.used)
                return s:ret(action)
            end
            if action == 500 then
                game.load_level_sounds("DESERT1")
                game.play_music("DESERT1")
                s.result = action
                s:wait(60)
                action = s.result
                self:on_event(part.on_used, event.used)
                return s:ret(action)
            end
            if action == 501 then
                game.load_level_sounds("VORTEX")
                game.fade_out_music()
                s.result = action
                s:wait(60)
                action = s.result
                self:on_event(part.on_used, event.used)
                return s:ret(action)
            end
        else
            -- 1: the line, wherever he looks.
            local player_yaw = game.get_player_yaw()
            s[-5] = game.play_event_line(self.param_c, player_yaw)
            local try_again = b2i(s[-5] == -1 and self.script_int_c < 1000)
            if try_again ~= 0 then
                s.result = try_again
                s:wait(15)
                try_again = s.result
                self:on_event(part.on_used, event.used)
                return s:ret(try_again)
            end
        end
    elseif game.get_babe_saved(self.script_int_c) == 0 then
        -- 600: a babe calls, if babe script_int_c is not saved yet, one is there, and the player looks within about
        -- 60 degrees of the direction of the trigger (4096 = a full turn).
        self.object_a = game.find_actor_by_model_prefix("BABE", 4)
        self.object_b = game.player
        s[-1] = math.abs(game.ring_difference(self.object_b.rot_y, self.rot_y, 4096))
        local try_again = b2i(self.object_a == 0 or s[-1] > 700)
        if try_again ~= 0 then
            s.result = try_again
            s:wait(15)
            try_again = s.result
            self:on_event(part.on_used, event.used)
            return s:ret(try_again)
        end
        s[-5] = game.play_babe_voice(3, self.object_a.pos_x, self.object_a.pos_y, self.object_a.pos_z)
        try_again = b2i(s[-5] == -1 and self.script_int_c < 1000)
        if try_again ~= 0 then
            s.result = try_again
            s:wait(15)
            try_again = s.result
            self:on_event(part.on_used, event.used)
            return s:ret(try_again)
        end
    end
    -- It is done. Now the flags of the level.
    local mode = self.script_int_d
    if mode ~= 0 then
        if mode ~= 3 then
            if mode ~= 1 then
                if mode ~= 2 then
                    return s:jump(part.finish)
                end
            end
            self:set_level_flag(self.removed_flag)
            self:clear_level_flag(self.required_flag)
            game.remove_actors_without_flag()
            return s:jump(part.finish)
        end
    end
    self:set_level_flag(self.removed_flag)
    s[-4] = 1
    return s:jump(part.finish)
end

-- The end of on_used, with its values: removes the trigger for good if s[-4] is 1. With a required_flag all other
-- things that need this flag go too.
function part.finish(self, s)
    local answer = b2i(s[-4] == 1)
    if answer ~= 0 then
        if self.required_flag == 0 then
            self:remove_self_with_respawn(-1)
            answer = -1
        else
            self:clear_level_flag(self.required_flag)
            self:set_respawn_delay(-1)
            game.remove_actors_without_flag()
            answer = -1
        end
    end
    return s:ret(answer)
end

-- Removes the trigger for good when the switch script_int_b is on. Runs at the beginning and whenever a shared value
-- has changed.
function part.check_switch(self, s)
    -- s[-2]: value of the switch, 0 when there is none; s[-1] is not used
    s:reserve(2)
    local switch_exists
    switch_exists, s[-2] = self:get_shared_value("SWITCH", self.script_int_b)
    if switch_exists == 0 then
        s[-2] = 0
    end
    local answer = s[-2]
    if answer ~= 0 then
        if self.required_flag == 0 then
            self:remove_self_with_respawn(-1)
            answer = -1
        else
            self:clear_level_flag(self.required_flag)
            self:set_respawn_delay(-1)
            game.remove_actors_without_flag()
            answer = -1
        end
    end
    self:on_event(part.check_switch, event.shared_value_changed)
    return s:ret(answer)
end

-- For triggers without a box: every half second, is the player nearer than param_b and on the right side? The
-- thousands of script_int_a name the side: 1, 2, 3 = his x, y, z is greater than that of the trigger, 4, 5, 6 = less.
function part.watch_side(self, s)
    -- s[-2]: 1 = he is on that side, s[-1]: which side
    s:reserve(2)
    while true do
        s[-2] = 0
        if self.player_distance_squared < i32(self.param_b * self.param_b) and self.param_b < 32768 then
            self.object_a = game.player
            s[-1] = idiv(self.script_int_a, 1000)
            local side = s[-1]
            if side ~= 1 then
                if side ~= 2 then
                    if side ~= 3 then
                        if side ~= 4 then
                            if side ~= 5 then
                                if side == 6 then
                                    if self.object_a.pos_z < self.pos_z then
                                        s[-2] = 1
                                    end
                                end
                            elseif self.object_a.pos_y < self.pos_y then
                                -- y grows downwards: he is above the trigger
                                s[-2] = 1
                            end
                        elseif self.object_a.pos_x < self.pos_x then
                            s[-2] = 1
                        end
                    elseif self.object_a.pos_z > self.pos_z then
                        s[-2] = 1
                    end
                elseif self.object_a.pos_y > self.pos_y then
                    s[-2] = 1
                end
            elseif self.object_a.pos_x > self.pos_x then
                s[-2] = 1
            end
            if s[-2] ~= 0 and game.pickups_blocked == 0 then
                s:call(part.on_used)
            end
        end
        s:wait(15)
    end
end
