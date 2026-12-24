-- Script dmcom (COMMON) of the item COMMON in BUZZ.
-- The music of the dance club in CITY1. Runs on the group DISCOM, whose members are the fields at the door (DISCOD).
-- script_int_a of the group: 1 = the player is inside, the dance music is wanted.

-- Waits for the wish to change, looks every 3 ticks and changes the piece while the music is silent.
-- s[-1]: ticks left of the silence before the dance music.
script("dmcom", "COMMON", function(self, s)
    s:reserve(1)
    self:on_event(part.on_level_left, event.level_left, 1)
    self.script_int_a = 0
    while true do
        if self.script_int_a ~= 0 then
            -- He came in: fade out in half a second, a second of patience in case he turns round at once.
            game.fade_out_music(15)
            s[-1] = 30
            while s[-1] > 0 and self.script_int_a == 1 do
                s[-1] = s[-1] - 3
                s:wait(3)
            end
            if self.script_int_a ~= 0 then
                game.set_music_variable(4, 1) -- variable 4: the piece of the dance club
                s:wait(25)
                game.fade_in_music(15)
                while self.script_int_a == 1 do
                    s:wait(3)
                end
                game.set_music_variable(4, 0) -- he has left: back to the piece of the level, without fading
            else
                game.fade_in_music(15) -- he went out again before the change
            end
        else
            s:wait(3)
        end
    end
end)

-- A field was walked through. No level is left here: DISCOD raises the same number on the group.
-- s[-1]: 1 = music on, 0 = off.
function part.on_level_left(self, s)
    s:reserve(1)
    self.script_int_a = s[-1]
end
