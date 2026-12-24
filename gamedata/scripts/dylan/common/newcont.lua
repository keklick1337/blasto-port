-- Script newcont (GLOBAL) of the item COMMON in DYLAN.
-- An extra continue, once for each level in which no enemy is left. The game starts it with the number of the level.
script("newcont", "GLOBAL", function(self, s)
    -- s[-3]: number of the level, s[-2]: brightness of the text, s[-1]: ticks left
    s:reserve(3)
    if game.set_story_flag_once(s[-3]) ~= 0 then
        return
    end
    s[-2] = 6000
    s[-1] = 200
    -- SPORT1: the first condition of the secret way to FORT1 (chiklet) and of the dancing pear in SPORT2 (pooplet).
    if s[-3] == 0 then
        game.set_cheat_flags(1024)
    end
    self.continues = self.continues + 1
    while true do
        local ticks_left = s[-1]
        s[-1] = s[-1] - 1
        if ticks_left == 0 then
            break
        end
        game.draw_text(256, 108, s[-2], "CONGRATULAT", "IONS!")
        game.draw_text(256, 132, s[-2], "NO ENEMIES ARE", " REMAINING")
        game.draw_text(256, 146, s[-2], "YOU NOW HAVE ", "ONE EXTRA", " CONTINUE")
        -- Fades out in the last 50 ticks.
        if s[-1] < 50 then
            s[-2] = idiv(i32(s[-1] * 6000), 50)
        end
        s:wait(1)
    end
end)
