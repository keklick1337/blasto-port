-- Script stetest (OBJ) of the item COMMON in PATHS.
-- A test of the makers that no level uses: an invisible box, param_b times as large as its model, that becomes the
-- box XENO1 when it is used.
script("stetest", "OBJ", function(self, s)
    game.debug_print("stetest start")
    -- It touches nothing and stays where it is. Kind 32: something to pick up.
    self.collision_mask = 0
    self.collision_kind = 32
    self.no_object_collision = 1
    self.drag_x = 0
    self.drag_y = 0
    self.drag_z = 0
    self.gravity = 0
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
    self:on_event(part.on_used, event.used)
end)

-- Touched or used by the player.
function part.on_used(self, s)
    self:spawn_sibling("XENO1")
end
