-- Script ES2ANT2 (LEVEL) of the item COMMON in LEVELS.
-- The passage DES2ANT2 from DESERT1 to the caves DESRTANT (the script of a level with eight letters lacks the first).
-- The music of the desert fades out when he enters it from there.

-- Runs when the passage is loaded, once.
script("ES2ANT2", "LEVEL", function(self, s)
    local _
    _ = s:with(game)
    s:call(part.fade_music_on_entering)
    _ = s.subject
    _ = s:end_with()
end)

-- Waits until the player is in the passage; looks once a second. Fades the music when he was in DESERT1 before.
-- The object of s:with is the game. s[-1]: number of the level he was in last, 0 = not known.
function part.fade_music_on_entering(self, s)
    local the_game = s.subject
    s:reserve(1)
    while true do
        s:wait(30)
        the_game = s.subject
        if the_game.player_level ~= 0 then
            if the_game.player_level.level_id == 26 then -- DES2ANT2, this passage
                break
            end
            s[-1] = the_game.player_level.level_id
        end
    end
    local from_desert = b2i(s[-1] == 7) -- DESERT1
    if from_desert ~= 0 then
        game.fade_out_music()
    end
    return s:ret(from_desert)
end
