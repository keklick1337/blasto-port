-- Script shrapnl (GLOBAL) of the item COMMON in MATT.
-- Throws pieces out of an explosion, one every 2 frames. The arguments:
-- s[-14]: type of the billboard. s[-13]: its colour as red, green, blue in one number, 0 = its own. s[-12]: what the
-- pieces leave behind them, see shrpnl. s[-11]: size. s[-10], s[-9], s[-8]: the place. s[-7]: number of pieces + 1.
-- s[-6]: how fast they fly sideways at most. s[-5]: how fast upwards at most.
-- s[-4], s[-3], s[-2]: velocity of the present piece. s[-1]: its billboard.
script("shrapnl", "GLOBAL", function(self, s)
    s:reserve(14)
    while true do
        s[-7] = s[-7] - 1
        if s[-7] == 0 then
            break
        end
        -- Sideways to any side ...
        s[-4] = game.random(s[-6])
        if game.random(2) ~= 0 then
            s[-4] = s[-4] * -1
        end
        s[-2] = game.random(s[-6])
        if game.random(2) ~= 0 then
            s[-2] = s[-2] * -1
        end
        -- ... and always up, 20 at least.
        s[-3] = game.random(s[-5]) + 20
        s[-3] = s[-3] * -1
        s[-1] = self:create_billboard(s[-14], s[-10], s[-9], s[-8], 0)
        game.set_billboard_size(s[-1], s[-11])
        if s[-13] ~= 0 then
            game.set_billboard_color(s[-1], sar(s[-13], 16) & 255, sar(s[-13], 8) & 255, s[-13] & 255)
        end
        -- The last number is how long it flies: the quicker they may be, the longer.
        self:spawn(at("shrpnl"), s[-1], s[-10], s[-9], s[-8], s[-4], s[-3], s[-2], s[-12], sar(s[-5], 2))
        self:spawn(part.freeze_picture, s[-1])
        s:wait(2)
    end
end)

-- Stops the animation of a piece after 0 to 3 frames, so that each shows another picture. s[-1]: the billboard.
function part.freeze_picture(self, s)
    s:reserve(1)
    s:wait(game.random(4))
    game.stop_billboard_animation(s[-1], 1)
end
