-- Script freezer (OBJ) of the item COMMON in MATT.
-- One shot of ice: from the player's freezer, or from an enemy or a machine. It lives a second.
-- script_int_a: 1 = something is right before the muzzle.
script("freezer", "OBJ", function(self, s)
    self.width = 80
    self.height = 80
    self.depth = 80
    -- A drag of 4096 keeps the whole speed.
    self.drag_x = 4096
    self.drag_y = 4096
    self.drag_z = 4096
    -- 4224 = 0x1080: tested along its way, moving platforms and doors count.
    self.collision_mask = 4224
    if self.script_int_a ~= 0 then
        return s:jump(part.on_hit)
    end
    self:spawn_sibling(part.end_after_lifetime)
    self:on_event(part.on_hit, event.hit)
    self:on_event(part.on_hit, event.touched_wall)
    while true do
        self:update_shot_trail()
        s:wait(1)
    end
end)

-- It touched an actor or a wall.
function part.on_hit(self, s)
    self:stop_script("wait")
    return s:jump(part.burst)
end

-- The end of the shot, in blue sparks. 4096: a shot at its end.
function part.burst(self, s)
    self:remove_trigger(event.touched_wall)
    self:remove_trigger(event.hit)
    self.collision_kind = 4096
    self:explode_shot()
    self:remove_self()
end

-- Beside the flight: ends the shot when it has hit nothing within 30 frames.
function part.end_after_lifetime(self, s)
    s:set_script_name("wait")
    s:wait(30)
    return s:jump(part.burst)
end
