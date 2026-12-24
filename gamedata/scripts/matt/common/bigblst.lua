-- Script bigBlst (GLOBAL) of the item COMMON in MATT.
-- A mushroom cloud of a chosen size and colour that grows out of a flash (a billboard that is there already), like the
-- one of the nuke (nukefx). No script of the game starts it.
-- s[-15]: the billboard of the flash, s[-14]: size, s[-13] to s[-11]: colour red, green, blue.
script("bigBlst", "GLOBAL", function(self, s)
    local _
    s:reserve(15)
    -- s[-7]: counter of the frames, s[-6]: size of the flash at the start, s[-5] to s[-3]: its place.
    s[-7] = 0
    s[-6] = game.get_billboard_size(s[-15])
    _, s[-5], s[-4], s[-3] = game.get_billboard_pos(s[-15])
    -- Billboard 16 is the fire of the nuke, 12 its cloud; s[-1] keeps only the cloud.
    s[-1] = self:create_billboard(16, s[-5], s[-4], s[-3], 0)
    game.set_billboard_size(s[-1], 25 * s[-14])
    game.set_billboard_color(s[-1], s[-13], s[-12], s[-11])
    s[-1] = self:create_billboard(12, s[-5], s[-4], s[-3], 0)
    game.set_billboard_size(s[-1], 50 * s[-14])
    game.set_billboard_color(s[-1], s[-13], s[-12], s[-11])
    -- First 3 frames: only the flash grows.
    s[-7] = 1
    while true do
        local goes_on = b2i(s[-7] < 4)
        s[-7] = s[-7] + 1
        if goes_on == 0 then
            break
        end
        -- This size is set over again at once: it has no effect.
        if s[-7] < 11 then
            game.set_billboard_size(s[-15], s[-6] + i32(i32(4 * s[-14]) * s[-7]))
        end
        game.set_billboard_size(s[-15], s[-6] + i32(i32(4 * s[-14]) * i32(s[-7] + 10)))
        s:wait(1)
    end
    -- Then 24 frames in which the flash grows on and the cloud rises (y grows downwards).
    s[-7] = 1
    while true do
        local goes_on = b2i(s[-7] < 25)
        s[-7] = s[-7] + 1
        if goes_on == 0 then
            break
        end
        if game.is_billboard_ended(s[-1]) ~= 0 then
            s[-1] = 0
        end
        if s[-7] < 11 then
            game.set_billboard_size(s[-15], s[-6] + i32(i32(4 * s[-14]) * s[-7]))
        end
        game.set_billboard_size(s[-15], s[-6] + i32(i32(4 * s[-14]) * i32(s[-7] + 14)))
        game.set_billboard_pos(s[-1], s[-5], s[-4] - i32(i32(15 * s[-14]) * s[-7]), s[-3])
        s:wait(1)
    end
    game.destroy_billboard(s[-15])
end)
