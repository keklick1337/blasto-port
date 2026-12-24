-- Script CFLAREG (TAGGED) of the item COMMON in DYLAN.
-- A green glow on a marked part of a model. It moves with the model and pulses.
script("CFLAREG", "TAGGED", function(self, s)
    self:on_event(at("TFLAREW", "on_message_received"), event.message_received, 1)
    -- vector_a: the middle of the part, first in the world, then from the actor the part belongs to.
    local _
    _, self.vector_a_x, self.vector_a_y, self.vector_a_z = self:get_part_center(0)
    self.vector_a_x = self.vector_a_x - self.actor.pos_x
    self.vector_a_y = self.vector_a_y - self.actor.pos_y
    self.vector_a_z = self.vector_a_z - self.actor.pos_z
    local offset_x = self.vector_a_x
    local offset_y = self.vector_a_y
    local offset_z = self.vector_a_z
    -- Billboard 4 is a flare; the last 1 fastens it to the actor.
    local owner = s:with(self.actor)
    local flare = owner:create_billboard(4, offset_x, offset_y, offset_z, 1)
    _ = s:end_with()
    self.billboards = flare
    game.set_billboard_size(self.billboards, 50)
    -- Brighter and darker, a third of a second each.
    while true do
        game.set_billboard_color(self.billboards, 15, 50, 15)
        s:wait(10)
        game.set_billboard_color(self.billboards, 5, 30, 5)
        s:wait(10)
    end
end)
