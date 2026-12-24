-- Script Xwalker (OBJ) of the item Xwalker in PATHS.
-- The pear that a shot of the xenomatic makes ("xenomtc"). It chases the player like any other, but when it gets into
-- a box "XENO1" it walks to the xeno switch that belongs to the box and presses it for him.
-- script_short_b: number of the switch, set by the box, 0 = none; script_short_c: counts frames of the start.
-- s[-3]: the actor it stands on, s[-1]: 1 = it has a floor.
script("Xwalker", "OBJ", function(self, s)
    s:reserve(3)
    s[-3] = 0
    s[-1] = 0
    s:call(at("setupAI"))
    self.collision_mask = 135 -- 0x87: walls, floors, actors, moving platforms
    self:replace_sense_flags(196635) -- 0x3001B: sight, near, floor, turning, animation, stays far away
    self:on_event(part.on_too_far, event.too_far)
    self:on_event(part.on_removed, event.removed)
    -- The sense for water for one frame, and dead at once if it came to be under water.
    self:set_sense_flags(128)
    s:wait(1)
    self:clear_sense_flags(128)
    if self.pos_y > self.water_y then
        self:spawn("death", 6)
        return
    end
    -- One second to find a floor under its feet (contact_flags 0x400).
    self.script_short_c = 0
    while true do
        local frames_left = b2i(self.script_short_c < 30)
        self.script_short_c = self.script_short_c + 1
        if frames_left == 0 or s[-1] ~= 0 then
            break
        end
        s:wait(1)
        if s[-3] == 0 then
            s[-3] = self.ground_actor
        end
        if self.contact_flags & 1024 ~= 0 then
            s[-1] = 1
        end
    end
    -- It fell longer than that: it breaks to pieces where it lands.
    if s[-1] == 0 then
        while self.contact_flags & 1024 == 0 do
            game.debug_print_value("xxx", self.contact_flags & 1024, self.ground_triangle, self.floor_y, self.pos_y)
            s:wait(1)
        end
        self.health = 0
        self:spawn("death", 6)
        return
    end
    self:on_event(at("hit"), event.hit)
    self:on_event(part.on_killed, event.killed)
    if s[-3] == 0 then
        s[-3] = self.ground_actor
    end
    if s[-3] ~= 0 then
        -- On a platform: param_a 2 lets "DoChase" stay there and shoot.
        self.param_a = 2
        self.home_pos_x = self.pos_x
        self.home_pos_z = self.pos_z
        self:spawn_sibling(at("DoChase"))
    elseif self:get_surface_type(1) ~= 7 then
        self:set_sense_flags(262144) -- 0x40000: does not leave its kind of ground
        self:spawn_sibling(at("DoChase"))
        game.debug_print("do chase")
    else
        -- Surface 7 is lava.
        s:wait(30)
        self:spawn("toashes", 0)
        game.debug_print("to ashes")
    end
    self:spawn_sibling(part.press_switch)
end)

-- s[-1]: 1 = too high or low, or the level is gone. Otherwise it goes only when the player is 14000 units away.
function part.on_too_far(self, s)
    s:reserve(1)
    if s[-1] == 1 then
        self:remove_self()
        return
    end
    if 196000000 < self.player_distance_squared then
        self:remove_self()
        return
    end
    game.debug_print_value("xwalk kill", self.player_distance_squared)
    self:on_event(part.on_too_far, event.too_far)
end

-- Far below 0 health it breaks to pieces (6), otherwise it falls dead (2).
function part.on_killed(self, s)
    if -100 < self.health then
        self:spawn("death", 2)
    else
        self:spawn("death", 6)
    end
end

-- Killed on the way to the switch: the switch is pressed all the same. s[-1]: the switch, not used.
function part.on_removed(self, s)
    local found
    s:reserve(1)
    if self.script_short_b ~= 0 then
        found, s[-1] = self:get_shared_value("SWITCH", self.script_short_b)
        if found ~= 0 then
            self:set_shared_value("SWITCH", self.script_short_b, 1)
        else
            self:create_shared_value("SWITCH", self.script_short_b, 1)
        end
    end
end

-- Waits for a box to name a switch, walks there and presses it. "XENSWCH" keeps the place of each switch in the shared
-- values SWPOSX, SWPOSY, SWPOSZ. s[-1]: frames it may still walk, s[-2]: z of the switch, s[-3]: the switch.
function part.press_switch(self, s)
    local found, _
    s:reserve(3)
    s[-1] = 240
    s:wait(1)
    while self.script_short_b == 0 do
        s:wait(3)
    end
    self:pause_script("control") -- no chasing meanwhile
    self:on_event(part.on_shared_value_changed, event.shared_value_changed, 1)
    game.debug_print("XWALK", self.script_short_b, "switch it")
    self.vector_a_z = 0
    found, s[-2] = self:get_shared_value("SWPOSZ", self.script_short_b)
    if found ~= 0 then
        _, self.home_pos_x = self:get_shared_value("SWPOSX", self.script_short_b)
        _, self.home_pos_y = self:get_shared_value("SWPOSY", self.script_short_b)
        self.home_pos_z = s[-2]
        game.debug_print("XWALK to", self.home_pos_x, self.home_pos_y, self.home_pos_z)
        self:turn_to_home()
        self:set_anim(11) -- walking
        -- Until it is within 1000 units, for 8 seconds at most, or until the switch is pressed by somebody else.
        s[-1] = 240
        while true do
            s[-1] = s[-1] - 1
            local still_far = 1000000 < self:home_distance_squared_to_point(self.pos_x, self.pos_y, self.pos_z)
            if not still_far or s[-1] <= 0 or self.script_short_b == 0 then
                break
            end
            s:wait(1)
        end
    else
        game.debug_print("NO swposz!!!")
    end
    if self.script_short_b ~= 0 then
        self:set_anim(10) -- presses it
        self:wait_anim_finished()
        found, s[-3] = self:get_shared_value("SWITCH", self.script_short_b)
        if found ~= 0 then
            self:set_shared_value("SWITCH", self.script_short_b, 1)
        else
            self:create_shared_value("SWITCH", self.script_short_b, 1)
        end
    end
    self:turn_to_player()
    self.script_short_b = 0
    game.debug_print("XWALK OK")
    self:resume_script("control")
end

-- The switch it is on its way to was pressed: nothing to do any more. s[-1]: the switch.
function part.on_shared_value_changed(self, s)
    local found
    s:reserve(1)
    if self.script_short_b ~= 0 then
        found, s[-1] = self:get_shared_value("SWITCH", self.script_short_b)
        if found == 0 then
            s[-1] = 0
        end
        if s[-1] ~= 0 then
            s:wait(4)
            self.script_short_b = 0
        end
    end
end
