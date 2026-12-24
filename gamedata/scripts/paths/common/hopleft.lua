-- Script hopleft (OBJ) of the item COMMON in PATHS.
-- An attack from behind cover: the enemy runs to a hiding place, hops out at its side, shoots some times and hops
-- back. Two steps of his way are the hiding places on both sides of the cover: 6 against somebody in front, 7
-- against somebody behind; step 5 lies on the way from one to the other. The yaw of a point is where he looks there.
-- DoChase calls it. When the hiding place he needs is missing he attacks with homein.
-- From the placement: the last digit of param_b, how often he shoots (one more).
-- Argument s[-7]: not 0 = he hops out to the other side.
-- s[-6]: direction of the player from the hiding place, 0 = where step 6 looks. s[-5]: the hiding place he is at.
-- s[-4], s[-3]: animations to hop out and back (8 and 9). s[-2]: shots. s[-1]: a distance, without effect.
script("hopleft", "OBJ", function(self, s)
    local place_missing, _
    s:reserve(7)
    -- Without a point for step 0 he runs straight to place 6. Else he chooses the place below, as seen from step 0,
    -- and gets there by step 5.
    if self:get_waypoint_id_of(0) == 0 then
        s[-5] = 6
        s[-4] = 9
        s[-3] = 8
        if s[-7] ~= 0 then
            local out_anim, back_anim
            _, out_anim, back_anim = game.swap(s[-4], s[-3])
            s[-4] = out_anim
            s[-3] = back_anim
        end
        self:turn_to_waypoint(s[-5])
        self:set_turn_divisor(3)
        s:wait(5)
        self:set_anim(16) -- runs
        s[-1] = self:distance_squared_to_waypoint(s[-5])
        self:wait_near_waypoint(s[-5], s[-1])
    else
        s[-5] = 0
    end
    while true do
        -- On which side of the cover is the player?
        local place_x = self:get_waypoint_x(s[-5])
        local from_player_x = i32(place_x - game.get_player_x())
        local place_z = self:get_waypoint_z(s[-5])
        local yaw_to_player = self:angle_to(from_player_x, place_z - game.get_player_z())
        s[-6] = yaw_to_player - self:get_waypoint_value(6) & 4095
        if s[-6] >= 1024 and s[-6] <= 3072 then
            -- More than a quarter turn away, so behind: place 7. The sides are the other way round there.
            if s[-5] ~= 7 then
                s[-5] = 7
                s[-4] = 8
                s[-3] = 9
                if s[-7] ~= 0 then
                    local out_anim, back_anim
                    _, out_anim, back_anim = game.swap(s[-4], s[-3])
                    s[-4] = out_anim
                    s[-3] = back_anim
                end
                place_missing = b2i(self:get_waypoint_id_of(s[-5]) == 0)
                if place_missing ~= 0 then
                    break
                end
                self:turn_to_waypoint(5)
                self:set_anim(16)
                s[-1] = self:distance_squared_to_waypoint(5)
                self:wait_near_waypoint(5, s[-1])
                self:turn_to_waypoint(s[-5])
                self:set_turn_divisor(3)
                s:wait(5)
                self:set_anim(16)
                s[-1] = self:distance_squared_to_waypoint(s[-5])
                self:wait_near_waypoint(s[-5], s[-1])
            end
        elseif s[-5] ~= 6 then
            -- In front: place 6, the same way.
            s[-5] = 6
            s[-4] = 9
            s[-3] = 8
            if s[-7] ~= 0 then
                local out_anim, back_anim
                _, out_anim, back_anim = game.swap(s[-4], s[-3])
                s[-4] = out_anim
                s[-3] = back_anim
            end
            place_missing = b2i(self:get_waypoint_id_of(s[-5]) == 0)
            if place_missing ~= 0 then
                self:spawn_sibling(at("homein"), 5, 12, game.player)
                return s:ret(place_missing)
            end
            self:turn_to_waypoint(5)
            self:set_anim(16)
            s[-1] = self:distance_squared_to_waypoint(5)
            self:wait_near_waypoint(5, s[-1])
            self:turn_to_waypoint(s[-5])
            self:set_turn_divisor(3)
            s:wait(5)
            self:set_anim(16)
            s[-1] = self:distance_squared_to_waypoint(s[-5])
            self:wait_near_waypoint(s[-5], s[-1])
        end
        -- Slides exactly onto the point, a fifth of the way in each tick, until z or x is right; then sets the other.
        -- It looks at the one that is further off, but forgets that the distance in z can be negative.
        self:set_anim(0)
        local usual_collision_mask = self.collision_mask
        self.collision_mask = self.collision_mask & -2
        local own_x = self.pos_x
        local distance_x = i32(math.abs(i32(math.abs(i32(own_x - self:get_waypoint_x(s[-5]))))))
        local own_z = self.pos_z
        local z_is_further = i32(own_z - self:get_waypoint_z(s[-5])) >= distance_x
        s:hold(usual_collision_mask)
        if z_is_further then
            while true do
                local current_z = self.pos_z
                if current_z == self:get_waypoint_z(s[-5]) then
                    break
                end
                s:wait(1)
                local point_x = self:get_waypoint_x(s[-5])
                self.pos_x = game.approach(self.pos_x, point_x, 5)
                local point_z = self:get_waypoint_z(s[-5])
                self.pos_z = game.approach(self.pos_z, point_z, 5)
            end
            self.pos_x = self:get_waypoint_x(s[-5])
        else
            while true do
                local current_x = self.pos_x
                if current_x == self:get_waypoint_x(s[-5]) then
                    break
                end
                s:wait(1)
                local point_x = self:get_waypoint_x(s[-5])
                self.pos_x = game.approach(self.pos_x, point_x, 5)
                local point_z = self:get_waypoint_z(s[-5])
                self.pos_z = game.approach(self.pos_z, point_z, 5)
            end
            self.pos_z = self:get_waypoint_z(s[-5])
        end
        self.collision_mask = s:take()
        -- Looks along the cover, hops out, turns to the player and shoots.
        self:turn_to_yaw(self:get_waypoint_value(s[-5]))
        self:set_turn_divisor(3)
        s:wait(3)
        self:set_anim(s[-4])
        self:wait_anim_finished()
        self:turn_to_player()
        self:set_turn_divisor(3)
        s[-2] = -1
        self.collision_mask = self.collision_mask & -2
        while s[-2] < math.abs(imod(self.param_b, 10)) do
            self:set_anim(12) -- fires
            self:wait_anim_finished()
            s[-2] = s[-2] + 1
        end
        -- Hops back into cover.
        self.collision_mask = self.collision_mask | 1
        self:set_anim(s[-3])
        self:turn_to_yaw(self:get_waypoint_value(s[-5]))
        self:set_turn_divisor(3)
        s:wait(3)
        self:wait_anim_finished()
        s:wait(1)
    end
    self:spawn_sibling(at("homein"), 5, 12, game.player)
    return s:ret(place_missing)
end)
