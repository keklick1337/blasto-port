-- Script TFIREB2 (TAGGED) of the item COMMON in MATT.
-- A place in a wall that is hit by a fireball every 4 to 8 seconds: the fireball begins far in front of the wall and
-- flies to it. No level has one. vector_a: where it begins. vector_b: against its velocity.
script("TFIREB2", "TAGGED", function(self, s)
    local found, _
    -- Takes the messages and does nothing about them.
    self:on_event(at("TFIREBL", "on_message_received"), event.message_received, 1)
    self.active = 0
    self:claim_texture("FIREBALL")
    self:claim_texture("FIREGLOW")
    _, self.vector_b_x, self.vector_b_y, self.vector_b_z = self:get_part_polygon_normal(0, 0)
    found, self.vector_a_x, self.vector_a_y, self.vector_a_z = self:get_part_center(0)
    if found == 0 then
        return
    end
    -- The normal has the length 4096, so it begins 4096 before the wall.
    self.vector_a_x = self.vector_a_x + self.vector_b_x
    self.vector_a_y = self.vector_a_y + self.vector_b_y
    self.vector_a_z = self.vector_a_z + self.vector_b_z
    -- Speed 128.
    self.vector_b_x = sar(self.vector_b_x, 5)
    self.vector_b_y = sar(self.vector_b_y, 5)
    self.vector_b_z = sar(self.vector_b_z, 5)
    -- Not all at the same moment.
    s:wait(game.random(60))
    while true do
        -- 17: fireball without a sound.
        self.object_a = game.fire_shot(17, -self.vector_b_x, -self.vector_b_y, -self.vector_b_z)
        self.object_a.pos_x = self.vector_a_x
        self.object_a.pos_y = self.vector_a_y
        self.object_a.pos_z = self.vector_a_z
        self.object_a.gravity = 0
        s:wait(120 + game.random(120))
    end
end)
