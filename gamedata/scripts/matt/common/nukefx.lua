-- Script nukefx (GLOBAL) of the item COMMON in MATT.
-- The picture of an exploding nuke: flash, rings and a mushroom cloud that rises. Started by the game with the flash of
-- light it has made. s[-8]: that billboard. s[-7]: counter of the present phase. s[-6]: its size at the start.
-- s[-5], s[-4], s[-3]: the place. s[-2]: not used. s[-1]: the cloud.
script("nukefx", "GLOBAL", function(self, s)
    local _
    s:reserve(8)
    s[-7] = 0
    s[-6] = game.get_billboard_size(s[-8])
    _, s[-5], s[-4], s[-3] = game.get_billboard_pos(s[-8])
    local player = s:with(self.player)
    player:play_sound(2019978593, 59)
    _ = s:end_with()
    -- Red and grey light over the whole screen, and four rings one above the other.
    self:spawn(at("nkflsh"))
    self:spawn(at("scrflsh"), 15, 120, 120, 120, 1)
    self:spawn(at("nukerng", "stack_of_rings"), s[-5], s[-4], s[-3])
    -- 10 frames: the flash grows by 40 per frame.
    while true do
        local still_growing = b2i(s[-7] < 10)
        s[-7] = s[-7] + 1
        if still_growing == 0 then
            break
        end
        game.set_billboard_size(s[-8], s[-6] + 40 * s[-7])
        s:wait(1)
    end
    -- The fire, which is left to itself, and the cloud.
    s[-1] = self:create_billboard(16, s[-5], s[-4], s[-3], 0)
    game.set_billboard_size(s[-1], 250)
    s[-1] = self:create_billboard(12, s[-5], s[-4], s[-3], 0)
    game.set_billboard_size(s[-1], 500)
    -- 3 more frames of growing.
    s[-7] = 1
    while true do
        local still_growing = b2i(s[-7] < 4)
        s[-7] = s[-7] + 1
        if still_growing == 0 then
            break
        end
        game.set_billboard_size(s[-8], s[-6] + 40 * i32(s[-7] + 10))
        s:wait(1)
    end
    -- 24 frames: the flash grows on and the cloud rises by 150 per frame.
    s[-7] = 1
    while true do
        local still_rising = b2i(s[-7] < 25)
        s[-7] = s[-7] + 1
        if still_rising == 0 then
            break
        end
        if game.is_billboard_ended(s[-1]) ~= 0 then
            s[-1] = 0
        end
        -- Both branches do the same, in the original too.
        if s[-7] ~= 4 then
            game.set_billboard_size(s[-8], s[-6] + 40 * i32(s[-7] + 14))
            game.set_billboard_pos(s[-1], s[-5], s[-4] - 150 * s[-7], s[-3])
            s:wait(1)
        else
            game.set_billboard_size(s[-8], s[-6] + 40 * i32(s[-7] + 14))
            game.set_billboard_pos(s[-1], s[-5], s[-4] - 150 * s[-7], s[-3])
            s:wait(1)
        end
    end
    game.destroy_billboard(s[-8])
end)
