-- Script CAGESWD (OBJ) of the item CAGEGO in PATHS.
-- Like "CAGESW", but the cage counts the hits and bursts at the fifth; a pear comes out in the place of the babe.
-- Left over: no script of the game starts it, and the script PEARSP it wants to go on with does not exist.
-- object_a: the babe, object_b: the pear, script_short_b: number of hits, script_short_a: greatest speed of the
-- swinging in "CAGEGO", script_int_c: 0 = a hit does not change the swinging. s[-1]: what hit it.
script("CAGESWD", "OBJ", function(self, s)
    s:reserve(1)
    -- Looks at the kind of what hit it; object_a is only borrowed for that.
    local babe_before = self.object_a
    self.object_a = s[-1]
    local is_shot = self.object_a.collision_kind & 4100 ~= 0 -- 4: a shot of the player, 0x1000: a xenomatic shot
    s:hold(babe_before)
    if not is_shot then
        self.object_a = s:take()
        return
    end
    self.object_a = s:take()
    game.debug_print("send ", "swingX")
    if self.script_int_c ~= 0 and self.script_short_a < 100 then
        self.script_short_a = self.script_short_a + 20
    end
    self.script_short_b = self.script_short_b + 1
    -- The kind is the letters "NMVE": "BABE" plays animation 2 four times and stays on her place.
    game.send_message(self.object_a, 1163283790, 4, 2)
    if self.script_short_b <= 3 then
        self:on_event(at("CAGESWD"), event.hit)
    else
        self:on_event(part.on_hit, event.hit)
    end
end)

-- The last hit: the cage falls to pieces while the model of the pear is loaded. s[-1]: step of the falling, 8 to 400.
function part.on_hit(self, s)
    s:reserve(1)
    game.debug_print("explode")
    self:on_event(part.on_model_loaded, event.model_loaded)
    self:request_model("PEAR1", 0)
    self.script_short_a = 0
    s[-1] = 0
    while s[-1] < 400 do
        local shatter_step = i32(s[-1] + 8)
        s[-1] = shatter_step
        self:shatter_model(1, shatter_step, self.height)
        s:wait(1)
    end
    self.hidden = 1
    self.no_object_collision = 1
    self:pause_script("control")
end

-- Puts the pear where the babe is, takes her away, waits until the pear stands on a floor and goes for good.
function part.on_model_loaded(self, s)
    local _
    s:reserve(2)
    local babe = s:with(self.object_a)
    babe:set_anim(1)
    _ = s:end_with()
    babe = s:with(self.object_a)
    babe:detach_from_parent()
    _ = s:end_with()
    self.object_a.rot_x = 0
    self.object_a.rot_y = self.rot_y
    self.object_a.rot_z = 0
    babe = s:with(self.object_a)
    local new_pear = babe:spawn_actor("PEAR1", "")
    _ = s:end_with()
    self.object_b = new_pear
    self.object_a.hidden = 1
    local pear = s:with(self.object_b)
    pear:apply_character_defaults()
    _ = s:end_with()
    pear = s:with(self.object_b)
    pear:set_sense_flags(65536) -- 0x10000: the game runs its animation
    _ = s:end_with()
    self.object_b.collision_mask = 2 -- floors carry it
    babe = s:with(self.object_a)
    babe:remove_self()
    _ = s:end_with()
    s:wait(2)
    while self.object_b.ground_triangle == 0 do
        s:wait(1)
    end
    pear = s:with(self.object_b)
    pear:spawn_sibling("PEARSP")
    _ = s:end_with()
    self:set_respawn_delay(-1) -- never again
    self:remove_self()
end
