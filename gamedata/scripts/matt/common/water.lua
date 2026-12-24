-- Script water (GLOBAL) of the item COMMON in MATT.
-- A blue ring that spreads on the ground where a frozen figure melts. s[-6], s[-5], s[-4]: the place.
-- s[-3]: radius in steps of 7. s[-2]: colour. s[-1]: brightness.
script("water", "GLOBAL", function(self, s)
    s:reserve(6)
    s[-3] = 25
    -- From 182 to 308 within 19 frames, darker and darker.
    while true do
        s[-3] = s[-3] + 1
        if s[-3] >= 45 then
            break
        end
        s[-1] = i32(44 - s[-3]) * 5
        -- Red, green, blue and an empty byte: blue, with half as much green. The 1 keeps black from being the grey 0.
        s[-2] = i32(sar(s[-1], 1) << 16) | i32(s[-1] << 8) | 1
        game.draw_energy_ring(7 * s[-3], 5, s[-2], s[-2], s[-6], s[-5], s[-4], 40, 5, 0)
        s:wait(1)
    end
end)
