-- Script SUPRSTM (OBJ) of the item DESERTA in MATT.
-- A springboard ("super steam"): whoever lands on it makes it bounce, and the player is thrown up. SUPRSW does the same
-- with a switch. No object placed in the levels uses either.
script("SUPRSTM", "OBJ", function(self, s)
    s:set_script_name("spring")
    self:on_event(part.on_touched_ground, event.touched_ground)
end)

-- Somebody landed on it: throws the player and swings up and down for about 20 ticks.
-- script_int_b: height of rest, script_short_a: speed, script_short_c: ticks it swings at least.
function part.on_touched_ground(self, s)
    self.script_int_b = self.pos_y
    self.script_short_a = 70
    self.script_short_c = 20
    self.object_a = game.player
    self:spawn_sibling(part.throw_player)
    while true do
        self.pos_y = self.pos_y + self.script_short_a
        -- Always pulled back to the height of rest.
        if self.script_int_b >= self.pos_y then
            self.script_short_a = self.script_short_a + 30
        else
            self.script_short_a = self.script_short_a - 30
        end
        self.script_short_c = self.script_short_c - 1
        if i32(math.abs(i32(self.pos_y - self.script_int_b))) < 30 and self.script_short_a > 0 and self.script_short_c < 0 then
            break
        end
        s:wait(1)
    end
    self.pos_y = self.script_int_b
    self:on_event(part.on_touched_ground, event.touched_ground)
end

-- Lets the player jump (animation 20). param_c of the player is the speed of the jump: 10 for each step of the number
-- of this object's first waypoint, or 150 when it has none; negative = up.
function part.throw_player(self, s)
    local _
    self.script_int_a = self:get_waypoint_id(0)
    if self.script_int_a ~= 0 then
        self.script_int_a = self.script_int_a * -10
    else
        self.script_int_a = -150
    end
    self.object_a.param_c = self.script_int_a
    self.object_a.script_short_a = 0 -- the clock of his state
    local player = s:with(self.object_a)
    player:set_anim(20)
    _ = s:end_with()
end
