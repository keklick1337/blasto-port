-- Script EVILMSG (GLOBAL) of the item FORT1 in MATT.
-- The text on the screen after Evil Blasto is dead: the doors of the hall ("the hub") are open now.
-- s[-1]: ticks left, s[-2]: brightness of the text, 6000 at first.
script("EVILMSG", "GLOBAL", function(self, s)
    local ticks_left
    s:reserve(2)
    s[-2] = 6000
    s[-1] = 200
    while true do
        ticks_left = s[-1]
        s[-1] = s[-1] - 1
        if ticks_left == 0 then
            break
        end
        -- Centred on x = 256; the pieces of a line are joined, they are short because of the original's text arguments.
        game.draw_text(256, 108, s[-2], "CONGRATULAT", "IONS!")
        game.draw_text(256, 132, s[-2], "YOU HAVE GAINED", " CONTROL OF ", "THE HUB!")
        game.draw_text(256, 146, s[-2], "YOU MAY RETURN ", "HERE AT ANY ", "TIME FROM")
        game.draw_text(256, 160, s[-2], "THE PAUSE MENU")
        -- Fades out during the last 50 ticks.
        if s[-1] < 50 then
            s[-2] = idiv(i32(s[-1] * 6000), 50)
        end
        s:wait(1)
    end
end)
