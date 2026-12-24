-- Script lipsync (OBJ) of the item COMMON in PATHS.
-- An actor speaks in a cut scene: his mouth runs through four pictures, a new one every 3 ticks. The camera script
-- SCRCAMM starts it.
-- Arguments: s[-6] which of the two faces of the model (see set_mouth), s[-5] size of a picture in the texture,
-- s[-4] ticks he speaks, s[-3] picture of the mouth afterwards. s[-2]: ticks left, s[-1]: the picture, 0 to 3.
script("lipsync", "OBJ", function(self, s)
    s:reserve(6)
    self:stop_script("lipsync") -- the one before
    s:set_script_name("lipsync")
    game.debug_print("lipsyncA")
    s[-2] = s[-4]
    s[-1] = 0
    while s[-2] > 0 do
        s:push(s[-6], s[-5], s[-1])
        s:call(part.set_mouth, 3)
        s[-1] = s[-1] + 1 & 3
        s[-2] = s[-2] - 3
        s:wait(3)
    end
    s:push(s[-6], s[-5], s[-3])
    s:call(part.set_mouth, 3)
    game.debug_print("lipsyncB", s[-3])
end)

-- Shows picture s[-1] of the mouth. The four stand two by two in the texture: bit 2 is the row or column of the first
-- coordinate, bit 1 that of the second. s[-3]: 0 = sets face_texture_a and b, else c and d. s[-2]: size of a picture.
function part.set_mouth(self, s)
    local texture_offset
    s:reserve(3)
    if s[-3] ~= 0 then
        self.face_texture_c = ((s[-1] & 2) >> 1) * s[-2]
        texture_offset = (s[-1] & 1) * s[-2]
        self.face_texture_d = texture_offset
    else
        self.face_texture_a = ((s[-1] & 2) >> 1) * s[-2]
        texture_offset = (s[-1] & 1) * s[-2]
        self.face_texture_b = texture_offset
    end
    return s:ret(texture_offset)
end
