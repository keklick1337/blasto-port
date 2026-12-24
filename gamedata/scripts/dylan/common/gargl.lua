-- Script GARGL (OBJ) of the item COMMON in DYLAN.
-- A gargoyle of FORT8. When it is hit it jumps off, falls to the height of its first mark, and then swims there as a
-- platform (BWPPLAT).
script("GARGL", "OBJ", function(self, s)
    local _
    self:on_event(part.on_hit, event.hit)
    -- vector_a: where it falls to
    _, self.vector_a_x, self.vector_a_y, self.vector_a_z = self:get_mark_of_model(0)
end)

-- The fall. script_short_a: speed, upwards at first (y grows downwards).
function part.on_hit(self, s)
    self.script_short_a = -80
    while self.pos_y < self.vector_a_y do
        self.pos_y = self.pos_y + self.script_short_a
        -- The results are not used, so it falls straight down. Meant was a move towards the mark.
        game.approach(self.pos_x, self.vector_a_x, 12)
        game.approach(self.pos_z, self.vector_a_z, 12)
        self.script_short_a = self.script_short_a + 7
        s:wait(1)
    end
    self:play_sound("bl01", 38)
    self.pos_y = self.vector_a_y
    return s:jump(at("BWPPLAT"))
end
