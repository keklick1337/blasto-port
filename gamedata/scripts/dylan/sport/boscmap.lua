-- Script BOSCMAP (TAGGED) of the item SPORT in DYLAN.
-- Three pictures in the level that run through eight images and can be shot to pieces ("smshwal"). When all three are
-- broken it sets level flag 180, the flag of the secret switch that opens a door for later.
-- script_int_a: the array of "smshwal", bit 4 of an entry = this part is broken.
-- s[-5]: part 0 to 2, s[-4]: image 0 to 7, s[-3] and s[-2]: its place in the texture,
-- s[-1]: broken parts found in this round.
script("BOSCMAP", "TAGGED", function(self, s)
    s:reserve(5)
    self:spawn("smshwal")
    s:wait(1)
    s[-4] = 0
    while true do
        -- The texture holds the images in two rows of four; 4096 is its full width and height.
        s[-3] = (s[-4] & 3) * 1024
        s[-2] = (s[-4] & 4) * 512
        s[-1] = 0
        s[-5] = 0
        while true do
            local part_left = b2i(s[-5] < 3)
            if part_left == 0 then
                break
            end
            local part_state = game.get_array(self.script_int_a, s[-5]) or part_left
            if part_state & 4 ~= 0 then
                s[-1] = s[-1] + 1
            else
                self:scroll_part_texture(s[-5], "", s[-3], s[-2], 4096, 4096)
            end
            s:wait(1)
            s[-5] = s[-5] + 1
        end
        if s[-1] == 3 then
            break
        end
        s[-4] = s[-4] + 1 & 7
    end
    self:set_surface_level_flag(180)
end)
