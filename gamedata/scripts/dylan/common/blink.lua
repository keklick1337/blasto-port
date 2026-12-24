-- Script blink (OBJ) of the item COMMON in DYLAN.
-- Eyes that blink: the picture of the face is moved for a moment. The eyebot starts it.
script("blink", "OBJ", function(self, s)
    while true do
        -- Open for 20 to 69 ticks.
        self.face_texture_a = 0
        self.face_texture_b = 0
        s:wait(20 + game.random(50))
        -- Closed for 4 ticks: the part of the texture 32 further on.
        self.face_texture_a = 32
        self.face_texture_b = 0
        s:wait(4)
    end
end)
