-- Script BABDISP (GLOBAL) of the item COMMON in DYLAN.
-- The lines BABES SAVED and BABES REMAINING on the screen. The babe starts it when she is saved.
script("BABDISP", "GLOBAL", function(self, s)
    -- s[-3]: ticks left, s[-2]: babes saved, s[-1]: babes remaining
    s:reserve(3)
    s[-3] = 90
    s[-2], s[-1] = game.get_babe_count()
    -- The babe is marked as saved only after this script has started: count her already.
    s[-2] = s[-2] + 1
    s[-1] = s[-1] - 1
    s:wait(50)
    -- Three seconds at full brightness.
    while true do
        local ticks_left = s[-3]
        s[-3] = s[-3] - 1
        if ticks_left == 0 then
            break
        end
        game.draw_babe_count(s[-2], s[-1], 100)
        s:wait(1)
    end
    -- Fades out: the brightness goes from 96 percent down to 0.
    s[-3] = 25
    while true do
        local ticks_left = s[-3]
        s[-3] = s[-3] - 1
        if ticks_left == 0 then
            break
        end
        game.draw_babe_count(s[-2], s[-1], s[-3] * 4)
        s:wait(1)
    end
end)
