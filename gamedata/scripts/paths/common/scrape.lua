-- Script scrape (OBJ) of the item COMMON in PATHS.
-- The sound of a crate (PSHCRAT) that is pushed over the floor: on while it moves along x or z, looked at every 4
-- ticks.
script("scrape", "OBJ", function(self, s)
    -- s[-4]: 1 = it moves, s[-3]: the same 4 ticks ago, s[-2] and s[-1]: x and z 4 ticks ago.
    s:reserve(4)
    s[-4] = 0
    s[-3] = 0
    s[-2] = self.pos_x
    s[-1] = self.pos_z
    while true do
        if i32(self.pos_x - s[-2]) | i32(self.pos_z - s[-1]) == 0 then
            s[-4] = 0
        else
            s[-4] = 1
        end
        if s[-4] ~= s[-3] then
            -- Sound 37: scraping.
            if s[-4] == 0 then
                game.stop_sound(game.get_main_sound_bank(), 37)
            else
                game.play_global_sound(game.get_main_sound_bank(), 37)
            end
        end
        s[-2] = self.pos_x
        s[-1] = self.pos_z
        s[-3] = s[-4]
        s:wait(4)
    end
end)
