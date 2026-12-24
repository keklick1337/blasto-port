-- Script PSPLAT (OBJ) of the item COMMON in DYLAN.
-- The platform PSPLT1 of FORT1. It goes down by 500 for each of the four pressure plates (PSPLATT) that is held down.
script("PSPLAT", "OBJ", function(self, s)
    local value_exists, _
    -- s[-1]: how many plates were down a tick ago, script_short_a: how many are down now
    s:reserve(1)
    s[-1] = 0
    value_exists, self.script_short_a = self:get_shared_value("PSPLAT", 0)
    if value_exists == 0 then
        self:create_shared_value("PSPLAT", 0, self.script_short_a)
    end
    while true do
        -- In every tick each plate that is down adds 1 to the shared value; it is set back to 0 here.
        _, self.script_short_a = self:get_shared_value("PSPLAT", 0)
        if self.script_short_a ~= s[-1] then
            s[-1] = self.script_short_a
            self:stop_script("movesnd")
            self:stop_loop_sound(2112)
            self:spawn_sibling(part.movesnd)
        end
        -- An eighth of the way that is left (y grows downwards).
        self.pos_y = self.pos_y + sar(i32(self.home_pos_y + self.script_short_a * 500 - self.pos_y), 3)
        self:set_shared_value("PSPLAT", 0, 0)
        s:wait(1)
    end
end)

-- The sound of the movement, for a second.
function part.movesnd(self, s)
    s:set_script_name("movesnd")
    self:start_loop_sound(game.get_ambient_sound_bank(), 18, 2112)
    s:wait(30)
    self:stop_loop_sound(2112)
end
