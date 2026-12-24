-- Script ricoSnd (OBJ) of the item COMMON in MATT.
-- The sound of a shot that bounces off, up to 7 semitones higher or lower each time. s[-1]: the pitch.
script("ricoSnd", "OBJ", function(self, s)
    s:reserve(1)
    s[-1] = game.get_sound_pitch("bl01", 33, -1)
    local offset = i32(game.random(15) - 7)
    s[-1] = s[-1] + offset
    game.slide_sound_pitch("bl01", 33, s[-1], 0, 2)
    self:play_sound("bl01", 33)
end)
