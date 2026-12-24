-- Script nkflsh (GLOBAL) of the item COMMON in MATT.
-- Red flash of the screen when a nuke explodes; fades out within half a second.
-- s[-1]: brightness, 15 down to 0.
script("nkflsh", "GLOBAL", function(self, s)
    s:reserve(1)
    s[-1] = 16
    while true do
        local steps_left = s[-1]
        s[-1] = s[-1] - 1
        if steps_left == 0 then
            break
        end
        -- 240 red and half of it green and blue at first. The last 1 lets the picture shine through.
        game.draw_screen_color(s[-1] << 4, s[-1] << 3, s[-1] << 3, 1)
        s:wait(1)
    end
end)
