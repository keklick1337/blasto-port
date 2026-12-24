-- Script flames (OBJ) of the item COMMON in MATT.
-- One puff out of the stream of flames of the player's flame thrower or of an enemy. It flies 30 frames and grows.
-- script_short_a: frames left. script_short_c: 1 = only to look at, does not collide (most puffs of a stream).
-- script_int_a: 1 = something is right before the muzzle. script_short_d: size of its billboard.
script("flames", "OBJ", function(self, s)
    if self.script_short_c ~= 0 then
        -- A bit that has no meaning for walls, floors and actors.
        self.collision_mask = 2048
    else
        self.width = 80
        self.height = 80
        self.depth = 80
        self.drag_x = 4096
        self.drag_y = 4096
        self.drag_z = 4096
        -- 4224 = 0x1080: tested along its way, moving platforms and doors count.
        self.collision_mask = 4224
    end
    self.script_short_a = 30
    -- A shot of the player (kind 4) into something near ends at once.
    if self.script_int_a ~= 0 and self.collision_kind == 4 then
        return s:jump(part.on_hit)
    end
    -- From now on it is a blast.
    self.collision_kind = 512
    self:spawn_sibling(part.end_after_lifetime)
    self:on_event(part.on_hit, event.hit)
    self:on_event(part.on_hit, event.touched_wall)
    self.script_short_d = game.get_billboard_size(self.billboards & 255)
    while true do
        self.script_short_a = self.script_short_a - 1
        -- Moves the billboard along and lets it grow.
        self:update_shot_trail()
        s:wait(1)
    end
end)

-- It touched an actor or a wall.
function part.on_hit(self, s)
    self:explode_shot()
    self:stop_script("wait")
    return s:jump(part.go_out)
end

-- The end of the flame. 4096: a shot at its end.
function part.go_out(self, s)
    self:remove_trigger(event.touched_wall)
    self:remove_trigger(event.hit)
    self.collision_kind = 4096
    self:remove_self()
end

-- Beside the flight: ends the flame when it has hit nothing in its time.
function part.end_after_lifetime(self, s)
    s:set_script_name("wait")
    s:wait(self.script_short_a)
    return s:jump(part.go_out)
end
