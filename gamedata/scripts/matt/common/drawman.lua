-- Script drawman (GLOBAL) of the item COMMON in MATT.
-- Shows the face with the number of lives for 100 frames: Blasto has found an extra life, or a bonus switch has given
-- him more health. See drawmen for a life that is lost.
-- s[-1]: frames left.
script("drawman", "GLOBAL", function(self, s)
    s:reserve(1)
    -- Both scripts use this name, so only one of them draws at a time.
    self:stop_script("drawmen")
    s:set_script_name("drawmen")
    -- 0 removes the face, 1 makes it, 2 draws it for this frame.
    game.show_lives(0)
    s[-1] = 100
    game.show_lives(1)
    while true do
        local frames_left = s[-1]
        s[-1] = s[-1] - 1
        if frames_left == 0 then
            break
        end
        game.show_lives(2)
        s:wait(1)
    end
    game.show_lives(0)
end)
