-- Script drawmen (GLOBAL) of the item COMMON in MATT.
-- Blasto has lost a life: takes it away after the scene of his death and shows the number that is left.
-- s[-1]: frames the face stays.
script("drawmen", "GLOBAL", function(self, s)
    s:reserve(1)
    self:stop_script("drawmen")
    s:set_script_name("drawmen")
    -- 0 removes the face, 1 makes it, 2 draws it for this frame.
    game.show_lives(0)
    if self.lives <= 1 then
        s[-1] = 50
    else
        s[-1] = 100
    end
    s:wait(110)
    self.lives = self.lives - 1
    -- Below 0 the game is over; waits until a continue gives new lives.
    while self.lives < 0 do
        s:wait(1)
    end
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
