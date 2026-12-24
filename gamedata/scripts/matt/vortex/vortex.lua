-- Script Vortex (GLOBAL) of the item Vortex in MATT.
-- The whirl that covers the screen when a whirlwind carries Blasto away. It is made of eight pictures, one more in
-- every tick: four large ones that turn quickly, then four smaller ones.
-- s[-3]: how long each picture stays, in ticks. s[-2]: number of the picture, 9 down to 1.
-- s[-1]: the colour, 8421504 = 0x808080, grey: the picture as it is.
script("Vortex", "GLOBAL", function(self, s)
    s:reserve(3)
    s[-2] = 10
    s[-1] = 8421504
    -- 9 to 6: sizes 450 to 300, turning by 180 to 120 per tick.
    while true do
        s[-2] = s[-2] - 1
        if s[-2] <= 5 then
            break
        end
        local size = i32(50 * s[-2])
        local turn_per_tick = i32(20 * s[-2])
        local sprite = game.create_vortex_sprite()
        self:spawn(part.turn_picture, size, s[-1], turn_per_tick, sprite, s[-3])
        s:wait(1)
    end
    -- 4 to 1: sizes 250 to 100, turning by 100 to 40 per tick.
    while true do
        s[-2] = s[-2] - 1
        if s[-2] == 0 then
            break
        end
        local size = 50 + sar(i32(100 * s[-2]), 1)
        local turn_per_tick = i32(20 + 20 * s[-2])
        local sprite = game.create_vortex_sprite()
        self:spawn(part.turn_picture, size, s[-1], turn_per_tick, sprite, s[-3])
        s:wait(1)
    end
end)

-- One picture of the whirl: turns, comes out of the dark in 32 ticks and fades in the last 32.
-- s[-10]: size, s[-9]: present colour (0xBBGGRR), s[-8]: angle per tick, s[-7]: the picture, s[-6]: ticks left.
-- s[-5]: present angle. s[-4], s[-3], s[-2]: red, green, blue of the full colour. s[-1]: ticks passed.
function part.turn_picture(self, s)
    s:reserve(10)
    s[-4] = s[-9] & 255
    s[-3] = sar(s[-9], 8) & 255
    s[-2] = sar(s[-9], 16) & 255
    s[-1] = 0
    while true do
        s[-6] = s[-6] - 1
        if s[-6] == 0 then
            break
        end
        s[-1] = s[-1] + 1
        -- A 32nd of the colour for each tick that has passed, or that is left.
        if s[-1] >= 32 then
            if s[-6] < 32 then
                s[-9] = i32(sar(s[-4], 5) * s[-6]) | i32(i32(sar(s[-3], 5) * s[-6]) << 8) | i32(i32(sar(s[-2], 5) * s[-6]) << 16)
            end
        else
            s[-9] = i32(sar(s[-4], 5) * s[-1]) | i32(i32(sar(s[-3], 5) * s[-1]) << 8) | i32(i32(sar(s[-2], 5) * s[-1]) << 16)
        end
        game.place_vortex_sprite(s[-7], s[-10], s[-5], s[-9])
        s[-5] = s[-5] + s[-8]
        s:wait(1)
    end
    game.destroy_screen_sprite(s[-7])
end
