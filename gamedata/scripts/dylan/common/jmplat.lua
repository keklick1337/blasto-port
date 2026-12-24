-- Script JMPLAT (OBJ) of the item COMMON in DYLAN.
-- A jump pad: it swings like BNCBLK when the player lands on it, and throws him up into the air.
script("JMPLAT", "OBJ", function(self, s)
    -- Time of the last and of the last but one touch by the player.
    self.script_int_a = 0
    self.script_int_b = 0
    self:on_event(part.on_touched_ground, event.touched_ground, 1)
    self:on_event(part.on_deflected, event.deflected)
end)

-- Throws the player and swings once. on_touched_ground starts it.
function part.on_deflected(self, s)
    -- Less than 3 ticks between two touches: he has been standing here already.
    if i32(math.abs(i32(self.script_int_a - self.script_int_b))) < 3 then
        self:on_event(part.on_deflected, event.deflected)
        return
    end
    self.script_short_b = self.pos_y -- height at rest
    self.script_short_a = 70 -- speed, downwards at first (y grows downwards)
    self.script_short_c = 20 -- ticks it swings at least
    self.object_a = game.player
    self:spawn_sibling(part.throw_player)
    while true do
        self.pos_y = self.pos_y + self.script_short_a
        -- Always pulled back to the height at rest.
        if self.script_short_b >= self.pos_y then
            self.script_short_a = self.script_short_a + 30
        else
            self.script_short_a = self.script_short_a - 30
        end
        self.script_short_c = self.script_short_c - 1
        -- Stops when it comes down past the height at rest and the time is over.
        if i32(math.abs(i32(self.pos_y - self.script_short_b))) < 30 and self.script_short_a > 0 and self.script_short_c < 0 then
            break
        end
        s:wait(1)
    end
    self.pos_y = self.script_short_b
    self:on_event(part.on_deflected, event.deflected)
end

-- Lets the player (object_a) jump. Byte 0 of the waypoints in the placement is the speed / 10, 15 if there is none.
function part.throw_player(self, s)
    -- script_int_a held the time of the touch; it is the speed for now, upwards is negative.
    self.script_int_a = self:get_waypoint_id(0)
    if self.script_int_a ~= 0 then
        self.script_int_a = self.script_int_a * -10
    else
        self.script_int_a = -150
    end
    self.object_a.param_c = self.script_int_a -- on the player: speed of the jump
    self.object_a.script_short_a = 0
    local player = s:with(self.object_a)
    player:set_anim(20)
    local _ = s:end_with()
end

-- Something is on the pad, s[-1] says who. Counts only for the player on foot (movement mode 0).
function part.on_touched_ground(self, s)
    s:reserve(1)
    if game.player ~= s[-1] then
        return
    end
    if game.movement_mode ~= 0 then
        return
    end
    self.script_int_b = self.script_int_a
    self.script_int_a = game.game_time
    self:raise_event(event.deflected)
end
