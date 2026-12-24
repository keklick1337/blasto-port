-- Script shrpnl (GLOBAL) of the item COMMON in MATT.
-- The flight of one piece of an explosion (see shrapnl): a billboard in an arc with something behind it.
-- s[-11]: the billboard. s[-10], s[-9], s[-8]: the place. s[-7], s[-6], s[-5]: the velocity. s[-4]: what it leaves
-- behind: 1 steam and smoke, 2 cyan smoke, 4 blue sparks, else nothing. s[-3]: frames left, 10 more than given.
-- s[-2]: emitter of the steam. s[-1]: the steam follows as long as more frames than this are left.
script("shrpnl", "GLOBAL", function(self, s)
    s:reserve(11)
    s[-3] = s[-3] + 10
    s[-1] = s[-3] - 20
    if s[-4] == 1 then
        s[-2] = game.create_emitter(5, s[-10], s[-9], s[-8], 8, 0)
        game.set_emitter_frames_left(s[-2], 21)
    end
    while true do
        local frames_left = s[-3]
        s[-3] = s[-3] - 1
        if frames_left == 0 then
            break
        end
        s[-10] = s[-10] + s[-7]
        s[-9] = s[-9] + s[-6]
        s[-8] = s[-8] + s[-5]
        -- Gravity.
        s[-6] = s[-6] + 10
        game.set_billboard_pos(s[-11], s[-10], s[-9], s[-8])
        local trail = s[-4]
        if trail == 1 then
            -- For the first 20 frames, 30 above the piece.
            if s[-3] > s[-1] then
                game.set_emitter_pos(s[-2], s[-10], s[-9] - 30, s[-8])
            end
            -- A small puff every 8 frames; the clock is the same for all pieces. self is the game here.
            if self.game_time & 7 == 0 then
                game.create_emitter(10, s[-10], s[-9], s[-8], 4, 0)
            end
        elseif trail ~= 4 then
            if trail == 2 then
                if self.game_time & 7 == 0 then
                    game.create_emitter(20, s[-10], s[-9], s[-8], 4, 0)
                end
            end
        elseif self.game_time & 7 == 0 then
            game.create_emitter(16, s[-10], s[-9], s[-8], 4, 0)
        end
        s:wait(1)
    end
    game.destroy_billboard(s[-11])
end)
