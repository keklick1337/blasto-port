-- Script PSPLATT (OBJ) of the item COMMON in DYLAN.
-- One of the four pressure plates of FORT1 (PRSR0 to 3). It sinks while something stands on it and counts in the shared
-- value PSPLAT, which moves the platform PSPLAT.
script("PSPLATT", "OBJ", function(self, s)
    local value_exists, _
    -- s[-1]: 0 stands still, 1 rises, 2 sinks; only for the sound
    s:reserve(1)
    s[-1] = 0
    self:on_event(part.on_touched_ground, event.touched_ground, 1)
    value_exists, self.script_short_a = self:get_shared_value("PSPLAT", 0)
    if value_exists == 0 then
        self:create_shared_value("PSPLAT", 0, 0)
    end
    self.script_int_b = self.pos_y -- height at rest
    self.script_int_a = -123456 -- time of the last touch: long ago
    while true do
        -- Touched within the last 15 ticks.
        if i32(math.abs(i32(self.script_int_a - game.game_time))) <= 15 then
            -- Sinks by 50 a tick, 800 at most (y grows downwards).
            if self.pos_y >= i32(self.script_int_b + 800) then
                s[-1] = 0
            else
                self.pos_y = self.pos_y + 50
                if s[-1] == 0 or s[-1] == 1 then
                    s[-1] = 2
                    self:play_sound(game.get_main_sound_bank(), 45)
                end
            end
            -- script_short_a: how many plates are down in this tick, with this one
            _, self.script_short_a = self:get_shared_value("PSPLAT", 0)
            self.script_short_a = self.script_short_a + 1
            self:set_shared_value("PSPLAT", 0, self.script_short_a)
        elseif self.pos_y <= self.script_int_b then
            s[-1] = 0
        else
            self.pos_y = self.pos_y - 50
            if s[-1] == 0 or s[-1] == 2 then
                s[-1] = 1
                self:play_sound(game.get_main_sound_bank(), 45)
            end
        end
        s:wait(1)
    end
end)

-- Something is on the plate, no matter who.
function part.on_touched_ground(self, s)
    self.script_int_a = game.game_time + 1
end
