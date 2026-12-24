-- Script scrflsh (GLOBAL) of the item COMMON in MATT.
-- A colour over the whole screen that fades out. s[-8]: frames. s[-7], s[-6], s[-5]: red, green, blue. s[-4]: 1 = the
-- picture shines through. s[-3], s[-2], s[-1]: how much each colour loses per frame.
script("scrflsh", "GLOBAL", function(self, s)
    s:reserve(8)
    -- A new flash takes the place of the old one.
    self:stop_script("scrflsh")
    s:set_script_name("scrflsh")
    if s[-8] == 0 then
        return
    end
    s[-3] = idiv(s[-7], s[-8])
    s[-2] = idiv(s[-6], s[-8])
    s[-1] = idiv(s[-5], s[-8])
    while true do
        local frames_left = s[-8]
        s[-8] = s[-8] - 1
        if frames_left == 0 then
            break
        end
        game.draw_screen_color(s[-7], s[-6], s[-5], s[-4])
        -- No colour goes below 0.
        if i32(s[-7] - s[-3]) <= 0 then
            s[-7] = 0
        else
            s[-7] = s[-7] - s[-3]
        end
        if i32(s[-6] - s[-2]) <= 0 then
            s[-6] = 0
        else
            s[-6] = s[-6] - s[-2]
        end
        if i32(s[-5] - s[-1]) <= 0 then
            s[-5] = 0
        else
            s[-5] = s[-5] - s[-1]
        end
        s:wait(1)
    end
end)
