-- Script XENO1 (OBJ) of the item COMMON in PATHS.
-- An unseen box in FORT1 that belongs to a switch. A pear he makes with the Xenomatic and
-- that comes into the box learns the number of the switch, param_c, and goes to press it (Xwalker). Once the switch is
-- on, the box goes for good.
script("XENO1", "OBJ", function(self, s)
    game.debug_print("XENO", self.param_c, "begin")
    -- It stops nobody and stays where it is. What the kind 32768 is for is unknown.
    self.collision_mask = 0
    self.collision_kind = 32768
    self.no_object_collision = 1
    self.drag_x = 0
    self.drag_y = 0
    self.drag_z = 0
    self.gravity = 0
    -- param_b: how many times as large as its model.
    if self.param_b ~= 0 then
        self.width = self.width * self.param_b
        self.height = self.height * self.param_b
        self.bottom_offset = self.bottom_offset * self.param_b
        self.depth = self.depth * self.param_b
        -- 4096 = scale 1.0.
        local scale = i32(4096 * self.param_b)
        self.scale_x = scale
        self.scale_y = scale
        self.scale_z = scale
    end
    -- Placed by its middle: half of its height up.
    self.pos_y = self.pos_y - idiv(self.height, 2)
    self.rot_y = 0
    -- unknown_128: a switch of the game whose purpose is unknown; the box is visible only while it is on.
    if game.unknown_128 == 0 then
        self.hidden = 1
    end
    self:on_event(part.on_used, event.used, 1)
    self:on_event(part.on_shared_value_changed, event.shared_value_changed, 1)
end)

-- Somebody is in the box. s[-1]: who.
function part.on_used(self, s)
    local _
    s:reserve(1)
    self.object_a = s[-1]
    if self.object_a ~= game.player then
        game.debug_print("XENO tell alien", self.param_c, self.object_a.collision_kind, ":", self.object_a.creator)
    else
        game.debug_print_value("XENObox hit", " blasto")
    end
    -- Only pears (the first four letters of the model count) that somebody made, and that stand on the floor.
    local visitor = s:with(self.object_a)
    local is_pear = visitor:is_model_named("PEAR", 4)
    _ = s:end_with()
    if is_pear == 0 then
        return
    end
    if self.object_a.creator == 0 then
        return
    end
    if self.object_a.ground_triangle == 0 then
        return
    end
    -- Xwalker waits for a number here.
    self.object_a.script_short_b = self.param_c
end

-- Any shared value of the level has changed: is the switch on?
function part.on_shared_value_changed(self, s)
    -- s[-1]: state of the switch.
    s:reserve(1)
    local found
    found, s[-1] = self:get_shared_value("SWITCH", self.param_c)
    if found == 0 then
        s[-1] = 0
    end
    if s[-1] ~= 0 then
        game.debug_print("XENO2 switch ", "set kill self")
        self:remove_self_with_respawn(-1)
    end
end
