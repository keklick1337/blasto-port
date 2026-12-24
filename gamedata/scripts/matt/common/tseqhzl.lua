-- Script TSEQHZL (TAGGED) of the item COMMON in MATT.
-- The flame jets of SPORT2: like TSEQHAZ, but the flames are four times as quick and so reach much farther.
-- vector_b: velocity of the flames.
script("TSEQHZL", "TAGGED", function(self, s)
    local found
    self.active = 0
    -- Takes the messages and does nothing about them.
    self:on_event(at("SPITTER", "on_message_received"), event.message_received, 1)
    -- The part of the level may not be there yet.
    while true do
        found, self.vector_b_x, self.vector_b_y, self.vector_b_z = self:get_part_polygon_normal(0, 0)
        if found ~= 0 then
            break
        end
        s:wait(30)
    end
    -- The normal has the length 4096: 64, and doubled below it is a speed of 128.
    self.vector_b_x = sar(self.vector_b_x, 6)
    self.vector_b_y = sar(self.vector_b_y, 6)
    self.vector_b_z = sar(self.vector_b_z, 6)
    self.vector_b_x = self.vector_b_x + self.vector_b_x
    self.vector_b_y = self.vector_b_y + self.vector_b_y
    self.vector_b_z = self.vector_b_z + self.vector_b_z
    -- All jets begin at a multiple of 16 frames.
    s:wait(16 - (game.game_time & 15))
    return s:jump(at("TSEQHAZ", "burn_in_pattern"))
end)
