-- Script SNKLOG (OBJ) of the item COMMON in DYLAN.
-- A floating block in DESERT1, FORT7 and FORT8. It bobs, and sinks while someone stands on it.
script("SNKLOG", "OBJ", function(self, s)
    -- Only what is between these two heights is drawn: the part under the surface is not.
    self.clip_top_y = self.pos_y - 1000000
    self.clip_bottom_y = self.pos_y - 50
    self.draw_depth_offset = -32
    self.script_int_a = 0 -- time of the last touch
    self.script_int_c = self.pos_y -- height at rest
    self:on_event(part.on_touched_ground, event.touched_ground)
    s:call(part.norm)
end)

-- Bobs between 48 above and 16 below the height at rest, once in 32 ticks. script_short_b: phase (4096 = once).
function part.norm(self, s)
    self:stop_script("norm")
    s:set_script_name("norm")
    while true do
        local rest_height = self.script_int_c
        self.pos_y = rest_height + sar(i32(game.sine(self.script_short_b) - 2048), 7)
        self.script_short_b = self.script_short_b + 128
        s:wait(1)
    end
end

-- Someone is on it: sinks by 16 a tick for 6 ticks, then waits for the next touch.
function part.on_touched_ground(self, s)
    -- s[-2]: who is on it, not used; s[-1]: ticks it has been sinking
    s:reserve(2)
    -- A splash, but not again and again while he stays on it.
    if i32(game.game_time - self.script_int_a) > 10 then
        self:play_sound("bl01", 38)
    end
    self.script_int_b = self.script_int_a -- the touch before, not used
    self.script_int_a = game.game_time
    self:stop_script("norm")
    self:spawn(part.poschk)
    while true do
        local still_sinking = b2i(s[-1] < 5)
        s[-1] = s[-1] + 1
        if still_sinking == 0 then
            break
        end
        self.pos_y = self.pos_y + 16
        s:wait(1)
    end
    self.pos_y = self.pos_y + 16
    self:on_event(part.on_touched_ground, event.touched_ground)
end

-- Goes back to the height at rest by 8 a tick, also while it sinks; then it bobs again.
function part.poschk(self, s)
    self:stop_script("poschk")
    s:set_script_name("poschk")
    while i32(math.abs(i32(self.pos_y - self.script_int_c))) > 8 do
        self.pos_y = self.pos_y + sign(i32(self.script_int_c - self.pos_y)) * 8
        s:wait(1)
    end
    self:spawn(part.norm)
end
