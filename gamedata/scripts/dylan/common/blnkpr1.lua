-- Script blnkpr1 (OBJ) of the item COMMON in DYLAN.
-- Blinking like "blink", but with both pairs of face texture offsets. The tables of the characters (CHARDEF) name it.
script("blnkpr1", "OBJ", function(self, s)
    while true do
        -- Open for one to two seconds.
        self.face_texture_a = 0
        self.face_texture_b = 0
        self.face_texture_c = 0
        self.face_texture_d = 0
        s:wait(30 + game.random(30))
        -- Closed for 10 ticks: the part of the texture 32 further on.
        self.face_texture_a = 32
        self.face_texture_b = 0
        self.face_texture_c = 32
        self.face_texture_d = 0
        s:wait(10)
    end
end)
