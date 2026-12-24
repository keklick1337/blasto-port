-- Script TRIGOBJ (OBJ) of the item COMMON in DYLAN.
-- An invisible box that sets and clears flags of the level when the player touches it. Flags decide what is there:
-- things with a required_flag appear when it is set and are taken away when it is cleared.
-- script_int_d, from the placement: 0 = works once and is gone, 1 = works once, 2 = works every time.
script("TRIGOBJ", "OBJ", function(self, s)
    self.collision_kind = 32 -- like a pickup: who touches it uses it
    self.collision_mask = 0
    self.no_object_collision = 1
    self.drag_x = 0
    self.drag_y = 0
    self.drag_z = 0
    self.gravity = 0
    -- param_b: how many times as big as the model, 0 = as it is
    if self.param_b ~= 0 then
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
    self.rot_y = 0
    if game.unknown_128 == 0 then
        self.hidden = 1
    end
    self:on_event(part.on_used, event.used)
end)

-- The player touches the box.
function part.on_used(self, s)
    -- s[-2]: who touches it, not used; s[-1]: 1 = the box is removed at the end
    s:reserve(2)
    s[-1] = 0
    local mode = self.script_int_d
    if mode ~= 0 then
        if mode == 1 then
            self:set_level_flag(self.removed_flag)
            self:clear_level_flag(self.required_flag)
        elseif mode == 2 then
            self:set_level_flag(self.removed_flag)
            s:wait(15)
            self:on_event(part.on_used, event.used)
        end
    else
        -- Its removed_flag is set when it is removed.
        s[-1] = 1
    end
    -- From the placement: script_int_a one more flag to set, script_int_b and script_int_c flags to clear.
    if self.script_int_a ~= 0 then
        self:set_level_flag(self.script_int_a)
    end
    if self.script_int_b ~= 0 then
        self:clear_level_flag(self.script_int_b)
    end
    if self.script_int_c ~= 0 then
        self:clear_level_flag(self.script_int_c)
    end
    game.remove_actors_without_flag()
    if s[-1] == 1 then
        self:remove_self_with_respawn(-1)
    end
end
