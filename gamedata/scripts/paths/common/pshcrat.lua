-- Script PSHCRAT (OBJ) of the item COMMON in PATHS.
-- A crate the player can push (SPORT1 to SPORT3, FORT1). It moves a piece at a time along x or z, falls, scrapes and
-- lands with a thud. With a number in param_c its place is kept in the shared values CRATEX, CRATEY, CRATEZ, so that
-- it stands where it was left when the level comes back.
script("PSHCRAT", "OBJ", function(self, s)
    local _
    self.draw_depth_offset = -32
    -- Kind 1024: a solid thing.
    self.collision_kind = 1024
    self.ceiling_bounce = -2000
    self.ignore_platform = 1
    -- Sense 131072: not removed when it is far away; part.on_too_far decides.
    self:set_sense_flags(131072)
    if self.param_c ~= 0 then
        -- script_short_a is only a place to put the value, tdetect uses it later.
        local has_saved_place
        has_saved_place, self.script_short_a = self:get_shared_value("CRATEX", self.param_c)
        -- The shared values hold world coordinates, without the offset at which the level lies at the moment.
        if has_saved_place ~= 0 then
            _, self.pos_x = self:get_shared_value("CRATEX", self.param_c)
            _, self.pos_y = self:get_shared_value("CRATEY", self.param_c)
            _, self.pos_z = self:get_shared_value("CRATEZ", self.param_c)
            self.pos_x = self.pos_x - self.level.offset_x
            self.pos_y = self.pos_y - self.level.offset_y
            self.pos_z = self.pos_z - self.level.offset_z
            game.debug_print("Crate Get ", self.param_c, "pos", self.pos_x, self.pos_y, self.pos_z)
        else
            self:create_shared_value("CRATEX", self.param_c, self.pos_x + self.level.offset_x)
            self:create_shared_value("CRATEY", self.param_c, self.pos_y + self.level.offset_y)
            self:create_shared_value("CRATEZ", self.param_c, self.pos_z + self.level.offset_z)
            game.debug_print("Crate Create ", self.param_c, "pos", self.pos_x + self.level.offset_x, self.pos_y + self.level.offset_y, self.pos_z + self.level.offset_z)
        end
    end
    -- work_vector: the last good place, see part.keep_off_slippery_floor.
    self.work_vector_x = self.pos_x
    self.work_vector_y = self.pos_y
    self.work_vector_z = self.pos_z
    -- Collides with floors (2) and actors (4).
    self.collision_mask = 6
    self:set_gravity(12)
    -- Along x and z about 3/4 of the speed is left each tick, along y all of it.
    self:set_drag(3050, 4096, 3050)
    self:on_event(part.on_too_far, event.too_far, 1)
    self:on_event(part.on_hit, event.hit, 1)
    self:on_event(part.on_touched_wall, event.touched_wall)
    self:spawn_sibling(at("tdetect"))
    self:spawn_sibling(at("scrape"))
    self:spawn_sibling(part.keep_off_slippery_floor)
end)

-- Runs all the time: a crate pushed onto a floor of kind 10 (slippery, conveyor) goes back to its last good place. One
-- that falls onto such a floor from above stays fixed where it lands.
function part.keep_off_slippery_floor(self, s)
    -- s[-1]: ticks in the air, up to 4. s[-2]: 1 = below the falling crate is a floor of kind 10.
    s:reserve(2)
    s[-1] = 0
    s[-2] = 0
    while true do
        if self.ground_triangle ~= 0 then
            s[-1] = 0
            if s[-2] ~= 0 then
                break
            end
            -- 1: the ground it stands on.
            if self:get_surface_type(1) ~= 10 then
                self.work_vector_x = self.pos_x
                self.work_vector_y = self.pos_y
                self.work_vector_z = self.pos_z
            else
                game.debug_print("moved to ", "nosave")
                self.pos_x = self.work_vector_x
                self.pos_y = self.work_vector_y
                self.pos_z = self.work_vector_z
                self.vel_x = 0
                self.vel_z = 0
            end
        elseif s[-1] <= 3 then
            s[-1] = s[-1] + 1
        elseif self.floor_triangle ~= 0 then
            -- 4: the floor somewhere below it.
            if self:get_surface_type(4) == 10 then
                s[-2] = 1
            end
        end
        s:wait(1)
    end
    -- It has landed on such a floor: held at this place for ever.
    game.debug_print("dropped on ", "nosave")
    self.work_vector_x = self.pos_x
    self.work_vector_y = self.pos_y
    self.work_vector_z = self.pos_z
    while true do
        self.pos_x = self.work_vector_x
        self.pos_y = self.work_vector_y
        self.pos_z = self.work_vector_z
        self.vel_x = 0
        self.vel_z = 0
        s:wait(1)
    end
end

-- Writes down its place, and removes the crate when it is left behind. s[-1]: 0 = the player is far away, 1 = it fell
-- out of the world; on_touched_wall calls it with -1 only to write down the place after a push.
function part.on_too_far(self, s)
    s:reserve(1)
    if self.param_c ~= 0 then
        local has_saved_place
        has_saved_place, self.script_short_a = self:get_shared_value("CRATEX", self.param_c)
        if has_saved_place == 0 then
            game.debug_print("oops CRATEX ", "RES not setup!")
        else
            self:set_shared_value("CRATEX", self.param_c, self.pos_x + self.level.offset_x)
            self:set_shared_value("CRATEY", self.param_c, self.pos_y + self.level.offset_y)
            self:set_shared_value("CRATEZ", self.param_c, self.pos_z + self.level.offset_z)
        end
    end
    if s[-1] == 0 then
        self:remove_self()
    end
    local fell_out = b2i(s[-1] == 1)
    if fell_out ~= 0 then
        -- A new one comes after 100 ticks.
        self:remove_self_with_respawn(100)
    end
    return s:ret(fell_out)
end

-- Shots do nothing to it.
function part.on_hit(self, s)
    s:reserve(1)
end

-- Somebody ran into it. s[-7]: who. If the player pushes it, the crate moves for two ticks.
function part.on_touched_wall(self, s)
    -- s[-6]: ticks to wait at most after the push. s[-5]: not used.
    -- s[-4]: 1 = it stood on an actor, not on the level; written only. s[-3]: on how many sides the player is blocked.
    -- s[-2], s[-1]: x and z of the direction of the push.
    s:reserve(7)
    self.object_a = s[-7]
    -- script_short_b: not 0 = cannot be pushed. Nothing in this script sets it.
    if self.object_a ~= game.player or self.script_short_b ~= 0 then
        self:on_event(part.on_touched_wall, event.touched_wall)
        return
    end
    -- Contact flags 2048 to 16384: a wall in front of the player and at his other three sides.
    s[-3] = 0
    if self.object_a.contact_flags & 8192 ~= 0 then
        s[-3] = s[-3] + 1
    end
    if self.object_a.contact_flags & 4096 ~= 0 then
        s[-3] = s[-3] + 1
    end
    if self.object_a.contact_flags & 2048 ~= 0 then
        s[-3] = s[-3] + 1
    end
    if self.object_a.contact_flags & 16384 ~= 0 then
        s[-3] = s[-3] + 1
    end
    -- He must be on foot (movement mode 0) and in the animation of pushing (9), or be blocked on two sides or more.
    if s[-3] <= 1 then
        if game.movement_mode ~= 0 or self.object_a.anim_id ~= 9 then
            self:on_event(part.on_touched_wall, event.touched_wall)
            return
        end
    end
    -- Contact flag 1024: it stands on something; without a triangle of the level that is an actor.
    s[-4] = 0
    if self.contact_flags & 1024 ~= 0 and self.ground_triangle == 0 then
        s[-4] = 1
    end
    self:pause_script("tdetect")
    -- For the two ticks also walls (1), looked for on all sides (512).
    local old_collision_mask = self.collision_mask
    self.collision_mask = 519
    local old_gravity = self.gravity
    self:set_gravity(12)
    local player_is_squeezed = s[-3] > 1
    s:hold(old_collision_mask)
    s:hold(old_gravity)
    -- Away from a squeezed player, otherwise the way he goes.
    if player_is_squeezed then
        s[-2] = self.pos_x - self.object_a.pos_x
        s[-1] = self.pos_z - self.object_a.pos_z
    else
        s[-2] = self.object_a.vel_x
        s[-1] = self.object_a.vel_z
    end
    -- Only along the axis with the larger part, 40 units in a tick.
    if i32(math.abs(s[-1])) >= i32(math.abs(s[-2])) then
        if s[-1] <= 0 then
            self.vel_z = -40
        else
            self.vel_z = 40
        end
    elseif s[-2] <= 0 then
        self.vel_x = -40
    else
        self.vel_x = 40
    end
    -- 4096: it keeps all of its speed.
    self:set_drag(4096, 4096, 4096)
    s:wait(1)
    if self.contact_flags & 1024 ~= 0 and self.ground_triangle == 0 then
        s[-4] = 1
    end
    s:wait(1)
    if self.contact_flags & 1024 ~= 0 and self.ground_triangle == 0 then
        s[-4] = 1
    end
    self.gravity = s:take()
    self.collision_mask = s:take()
    -- Pushed over an edge it falls straight down: up to 12 rounds of two ticks, or until it stands.
    self.collision_mask = self.collision_mask | 7
    self:set_gravity(12)
    s[-6] = 12
    s[-5] = 10
    while true do
        s[-6] = s[-6] - 1
        if self.contact_flags & 1024 ~= 0 or s[-6] <= 0 then
            break
        end
        self.vel_x = 0
        self.vel_z = 0
        s:wait(1)
        self.collision_mask = self.collision_mask | 7
        s:wait(1)
        self.collision_mask = self.collision_mask | 7
    end
    self:resume_script("tdetect")
    self:on_event(part.on_touched_wall, event.touched_wall)
    self:set_drag(3050, 4096, 3050)
    s:push(-1)
    s:call(part.on_too_far, 1)
end
