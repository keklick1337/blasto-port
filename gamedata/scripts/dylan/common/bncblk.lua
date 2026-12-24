-- Script BNCBLK (OBJ) of the item COMMON in DYLAN.
-- A block that swings up and down when the player lands on it. BOBLOG and SITLOG go on here.
script("BNCBLK", "OBJ", function(self, s)
    self:on_event(part.on_touched_ground, event.touched_ground, 1)
    self:on_event(part.on_deflected, event.deflected)
end)

-- One swing. on_touched_ground starts it in every tick in which the player is on the block.
function part.on_deflected(self, s)
    -- script_int_a, script_int_b: time of the last and of the last but one touch. Less than 3 ticks between them:
    -- the player has been standing here already, he did not land just now.
    if i32(math.abs(i32(self.script_int_a - self.script_int_b))) < 3 then
        self:on_event(part.on_deflected, event.deflected)
        return
    end
    self.script_short_b = self.pos_y -- height at rest
    self.script_short_a = 70 -- speed, downwards at first (y grows downwards)
    self.script_short_c = 20 -- ticks it swings at least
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

-- Something is on the block, s[-1] says who. Notes the time for the player only.
function part.on_touched_ground(self, s)
    s:reserve(1)
    if game.player ~= s[-1] then
        return
    end
    self.script_int_b = self.script_int_a
    self.script_int_a = game.game_time
    self:raise_event(event.deflected)
end
