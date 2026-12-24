-- Script randSnd (OBJ) of the item COMMON in MATT.
-- Plays a sound a little higher or lower each time, so that it does not become dull.
-- s[-6]: bank. s[-5]: number of the sound. s[-4]: how far the pitch may differ, half of it to each side, in semitones.
-- s[-3]: the usual pitch. s[-2]: not used. s[-1]: the pitch of this time.
script("randSnd", "OBJ", function(self, s)
    s:reserve(6)
    s[-3] = game.get_sound_pitch(s[-6], s[-5], -1)
    local usual_pitch = s[-3]
    local offset = game.random(s[-4])
    s[-1] = usual_pitch + (offset - sar(s[-4], 1))
    game.slide_sound_pitch(s[-6], s[-5], s[-1], 0, 2)
    self:play_sound(s[-6], s[-5])
    -- Back to the usual pitch for whoever plays it next.
    game.slide_sound_pitch(s[-6], s[-5], s[-3], 0, 2)
end)
