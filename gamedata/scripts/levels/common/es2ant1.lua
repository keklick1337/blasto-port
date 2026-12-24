-- Script ES2ANT1 (LEVEL) of the item COMMON in LEVELS.
-- The passage DES2ANT1 between the caves DESRTANT and DESERT1 (the script of a level with eight letters lacks the
-- first). It is silent in the passage and there is music at both ends. Once he is in the desert the passage goes away.

-- Runs when the passage is loaded: looks after the music until he is in the desert, then lets go of the passage.
script("ES2ANT1", "LEVEL", function(self, s)
    local _
    _ = s:with(game)
    s:call(part.follow_player_with_music)
    _ = s.subject
    _ = s:end_with()
    game.level_to_unload = self.level_id
    game.start_music(0)
end)

-- Looks ten times a second in which level the player is. Goes back when he was found in the desert more than ten times.
-- The object of s:with is the game. s[-1]: how often he was found in the desert, from 0 again when he turns round.
function part.follow_player_with_music(self, s)
    local the_game = s.subject
    local long_in_desert
    s:reserve(1)
    s[-1] = 0
    while true do
        s:wait(3)
        the_game = s.subject
        if the_game.player_level ~= 0 then
            local level_id = the_game.player_level.level_id
            if level_id == 25 then -- DES2ANT1, this passage
                s[-1] = 0
                game.fade_out_music()
                game.debug_print("musdown")
            elseif level_id == 8 then -- DESRTANT
                s[-1] = 0
                game.start_music(0)
                game.debug_print("musplay")
            elseif level_id == 7 then -- DESERT1
                game.debug_print("desert!")
                s[-1] = s[-1] + 1
                long_in_desert = b2i(s[-1] > 10)
                if long_in_desert ~= 0 then
                    break
                end
            end
        end
    end
    return s:ret(long_in_desert)
end
