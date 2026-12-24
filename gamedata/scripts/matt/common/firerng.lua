-- Script firerng (GLOBAL) of the item COMMON in MATT.
-- A ring of light on the ground that spreads from the place of an explosion and fades, in 14 frames.
-- s[-7] to s[-5]: the place, s[-4]: 2 = blue for ice, else orange for fire.
script("firerng", "GLOBAL", function(self, s)
    s:reserve(7)
    -- s[-3]: frame, s[-2]: brightness, s[-1]: colour.
    s[-3] = 1
    while true do
        local goes_on = b2i(s[-3] < 15)
        s[-3] = s[-3] + 1
        if goes_on == 0 then
            break
        end
        s[-2] = 100 - 5 * s[-3]
        -- 0xRRGGBB00. Orange: twice as much red as green, blue 10. The last bit keeps the number above plain grey.
        if s[-4] ~= 2 then
            s[-1] = i32(s[-2] << 25) | (i32(s[-2] << 16) | 2561)
        else
            s[-1] = i32(s[-2] << 8) | 1
        end
        game.draw_energy_ring(20 * s[-3], 1000, s[-1], 0, s[-7], s[-6] - 50, s[-5], 3, 0, 0)
        s:wait(1)
    end
end)
