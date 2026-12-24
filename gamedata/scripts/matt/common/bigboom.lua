-- Script bigBoom (GLOBAL) of the item COMMON in MATT.
-- A big explosion made of many small ones, one after the other at random places around a point. Used for the deaths of
-- large enemies and for the grenades of fire and ice.
-- s[-13]: type of the billboards, s[-12] to s[-10]: the middle, s[-9]: how far they lie apart, s[-8]: their size,
-- s[-7]: how many, s[-6]: colour (0xRRGGBB00, 0 = as it is), s[-5]: type of an emitter for each (0 = none),
-- s[-4]: the longest pause between two.
script("bigBoom", "GLOBAL", function(self, s)
    s:reserve(13)
    s[-9] = s[-9] << 1
    if s[-9] == 0 then
        s[-9] = 6
    end
    -- s[-3]: growth of the width with each explosion, s[-2]: the height they are spread over.
    if s[-9] >= 0 then
        s[-3] = 0
        s[-2] = s[-9]
    else
        -- A negative width: all on one level, and the circle becomes wider from one to the next.
        s[-3] = idiv(i32(-s[-9]), s[-7])
        s[-9] = s[-3]
        s[-2] = 2
    end
    while true do
        local booms_left = s[-7]
        s[-7] = s[-7] - 1
        if booms_left == 0 then
            break
        end
        -- A random place in the box around the middle.
        local center_x = s[-12]
        local corner_x = i32(center_x + game.random(s[-9]))
        local center_y = s[-11]
        local boom_x = i32(corner_x - sar(s[-9], 1))
        local corner_y = i32(center_y + game.random(s[-2]))
        local boom_y = i32(corner_y - sar(s[-2], 1))
        s[-1] = boom_y
        local center_z = s[-10]
        local corner_z = i32(center_z + game.random(s[-9]))
        self:spawn(part.explode_once, s[-13], boom_x, boom_y, corner_z - sar(s[-9], 1), s[-8], s[-6], s[-5])
        s:wait(game.random(s[-4]))
        s[-9] = s[-9] + s[-3]
    end
end)

-- One of the explosions. s[-8]: type of the billboard, s[-7] to s[-5]: place, s[-4]: size, s[-3]: colour, s[-2]: type
-- of the emitter, s[-1]: the billboard.
function part.explode_once(self, s)
    s:reserve(8)
    s[-1] = self:create_billboard(s[-8], s[-7], s[-6], s[-5], 0)
    -- Between half and one and a half times the size.
    local random_size = game.random(s[-4])
    game.set_billboard_size(s[-1], random_size + sar(s[-4], 1))
    if s[-3] ~= 0 then
        game.set_billboard_color(s[-1], sar(s[-3], 24) & 255, sar(s[-3], 16) & 255, sar(s[-3], 8) & 255)
    end
    game.set_billboard_depth_bias(s[-1], 100)
    if s[-2] ~= 0 then
        game.create_emitter(s[-2], s[-7], s[-6], s[-5], 12, 0)
    end
end
