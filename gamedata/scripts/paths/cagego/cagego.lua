-- Script CAGEGO (OBJ) of the item CAGEGO in PATHS.
-- A cage with a babe in it that swings on its chain until its switch is pressed; then it falls to pieces and she walks
-- out. "CAGE" makes the babe and starts this.
-- object_a: the babe, script_int_a: her number (also in param_c of the babe), param_b: number of the switch,
-- param_c: yaw of the cage. Shared value CAGE with the number of the babe: 0 = in it, 1 = saved, 3 = out of range.
-- script_short_a: greatest speed of the swinging, s[-2]: its present speed, s[-1]: a speed from the movement of the
-- babe, which the factor 0 switches off.
script("CAGEGO", "OBJ", function(self, s)
    local _
    s:reserve(2)
    -- Her place in the cage is mark 0 of the model, made relative because she hangs on the cage.
    _, self.object_a.home_pos_x, self.object_a.home_pos_y, self.object_a.home_pos_z = self:get_mark_of_model(0)
    game.debug_print("cageX", self.pos_x, self.pos_y, self.pos_z, " a", self.anim_id)
    game.debug_print("babeX", self.object_a.home_pos_x, self.object_a.home_pos_y, self.object_a.home_pos_z, " a", self.object_a.anim_id)
    self.object_a.home_pos_x = self.object_a.home_pos_x - self.pos_x
    self.object_a.home_pos_y = self.object_a.home_pos_y - self.pos_y
    self.object_a.home_pos_z = self.object_a.home_pos_z - self.pos_z
    self.object_a.rot_y = 2048
    s:set_script_name("control")
    self.script_short_b = 0
    s[-2] = 0
    self.script_short_a = 40
    -- Half a turn about x and about z: upright again, turned round. So rot_z swings about 2048 and not about 0.
    self.rot_x = 2048
    self.rot_y = self.param_c
    self.rot_z = 2048
    s:wait(1)
    self:spawn_sibling(part.wait_for_switch)
    while true do
        -- To one side: faster by 4 a frame until the middle is passed.
        while true do
            local roll = i32(self.rot_z + s[-2])
            self.rot_z = roll
            if roll > 2048 then
                break
            end
            local swing_speed = i32(s[-2] + 4)
            s[-2] = swing_speed
            if swing_speed > self.script_short_a then
                s[-2] = self.script_short_a
            end
            s:wait(1)
        end
        s[-1] = 0 * i32(self.object_a.vel_x + self.object_a.vel_y + self.object_a.vel_z)
        -- Each swing keeps 85 percent of the speed.
        local swing_limit = idiv(self.script_short_a * 85, 100)
        self.script_short_a = swing_limit
        if swing_limit < s[-1] then
            self.script_short_a = s[-1]
        end
        -- To the other side.
        while true do
            local roll = i32(self.rot_z + s[-2])
            self.rot_z = roll
            if roll < 2048 then
                break
            end
            local swing_speed = i32(s[-2] - 4)
            s[-2] = swing_speed
            if swing_speed < -self.script_short_a then
                s[-2] = -self.script_short_a
            end
            s:wait(1)
        end
        s[-1] = 0 * i32(self.object_a.vel_x + self.object_a.vel_y + self.object_a.vel_z)
        swing_limit = idiv(self.script_short_a * 85, 100)
        self.script_short_a = swing_limit
        if swing_limit < s[-1] then
            self.script_short_a = s[-1]
        end
        s:wait(1)
    end
end)

-- The switch is on: the cage falls to pieces and the babe comes out. s[-1]: step of the falling, 8 to 400.
function part.open_cage(self, s)
    local _
    s:reserve(1)
    self.object_a.param_b = 3 -- her animation until she is free
    s[-1] = 0
    while s[-1] < 400 do
        local shatter_step = i32(s[-1] + 8)
        s[-1] = shatter_step
        self:shatter_model(1, shatter_step, self.height)
        s:wait(1)
    end
    self.no_object_collision = 1
    self.hidden = 1
    s:stop_other_scripts()
    self:remove_all_triggers()
    self.object_a.collision_mask = self.object_a.collision_mask | 2 -- floors carry her now
    s:wait(1)
    self.object_a.param_b = 0
    local babe = s:with(self.object_a)
    babe:detach_from_parent()
    _ = s:end_with()
    self.object_a.rot_x = 0
    self.object_a.rot_y = self.rot_y
    self.object_a.rot_z = 0
    -- The kind is the letters "MOVE": "BABE" plays animation 11 (walking) 3 times and stays where that brings her.
    game.send_message(self.object_a, 1163284301, 3, 11)
    self.object_a.collision_mask = self.object_a.collision_mask | 2
    -- The cage itself stays as an invisible point: when it is out of range, she goes too.
    self.collision_mask = 0
    self:set_body_size(0, 0, 0)
    babe = s:with(self.object_a)
    babe:set_sense_flags(131072) -- 0x20000: stays when the player is far away
    _ = s:end_with()
    self:on_event(part.on_too_far, event.too_far)
    babe = s:with(self.object_a)
    babe:on_event(part.mark_babe_saved, 10) -- event.used: the player touched her
    _ = s:end_with()
    babe = s:with(self.object_a)
    babe:on_event(part.on_shared_value_changed, 65580, 1) -- event.shared_value_changed
    _ = s:end_with()
    return s:ret(1)
end

-- Runs on the free babe after each change of a shared value: when the cage is out of range she is removed and will be
-- in the cage again later. s[-1]: the value CAGE, param_c: her number.
function part.on_shared_value_changed(self, s)
    local found
    s:reserve(1)
    found, s[-1] = self:get_shared_value("CAGE", self.param_c)
    if found == 0 then
        s[-1] = 0
    end
    local babe_saved = game.get_babe_saved(self.param_c)
    game.debug_print("check remove", " cage", self.param_c, s[-1], babe_saved)
    if s[-1] ~= 3 then
        game.debug_print("cage remove ", ": new trigger")
        self:remove_trigger(event.shared_value_changed, part.on_shared_value_changed)
        self:on_event(part.on_shared_value_changed, event.shared_value_changed, 1)
    else
        game.debug_print("cage", " out of range")
        self:set_shared_value("CAGE", self.param_c, 0)
        self:remove_trigger(event.shared_value_changed, part.on_shared_value_changed)
        s:stop_other_scripts()
        self:remove_self()
    end
end

-- Runs on the cage; the babe hears of it through the shared value.
function part.on_too_far(self, s)
    s:reserve(1)
    game.debug_print("babe range", " removed")
    self:set_shared_value("CAGE", self.script_int_a, 3)
end

-- Runs on the babe when the player touches her.
function part.mark_babe_saved(self, s)
    s:reserve(1)
    self:set_shared_value("CAGE", self.param_c, 1)
end

-- Runs at the start and after each change of a shared value until the switch is on. Its number is that of the model
-- (CAGE04: 4), or param_b of the placement when the model has none. s[-1]: that number, s[-2]: the switch.
function part.wait_for_switch(self, s)
    local found
    s:reserve(2)
    local model_number = self:get_model_number()
    s[-1] = model_number
    if model_number ~= 0 then
        self.param_b = s[-1]
    end
    found, s[-2] = self:get_shared_value("SWITCH", self.param_b)
    if found == 0 then
        s[-2] = 0
    end
    if s[-2] == 0 then
        self:on_event(part.wait_for_switch, event.shared_value_changed)
    else
        s:call(part.open_cage)
    end
end
