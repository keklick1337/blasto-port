-- Script splosh (OBJ) of the item COMMON in MATT.
-- Splashing at the feet of someone who stands in running water; the game starts it every 4 frames.
-- s[-8], s[-7], s[-6]: how far the water runs per frame. s[-5]: the emitter. s[-4]: frames left.
-- s[-3], s[-2], s[-1]: the place, first seen from the actor, then in the world.
script("splosh", "OBJ", function(self, s)
    s:reserve(8)
    s[-3] = -100
    s[-2] = 0
    s[-1] = 0
    -- In turns at one foot and at the other, which is 80 ahead.
    if sar(game.game_time, 2) & 1 ~= 0 then
        s[-3] = s[-3] * -1
        s[-1] = 80
    end
    s[-3], s[-2], s[-1] = self:local_to_world(s[-3], s[-2], s[-1], 1)
    s[-5] = game.create_emitter(24, s[-3], s[-2], s[-1], 16, 0)
    s[-4] = 15
    game.set_emitter_frames_left(s[-5], 17)
    -- The splash goes along with the water for 15 frames.
    while true do
        local frames_left = s[-4]
        s[-4] = s[-4] - 1
        if frames_left == 0 then
            break
        end
        game.set_emitter_pos(s[-5], s[-3], s[-2], s[-1])
        s[-3] = s[-3] + s[-8]
        s[-2] = s[-2] + s[-7]
        s[-1] = s[-1] + s[-6]
        s:wait(1)
    end
end)
