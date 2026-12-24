-- Script camobj (OBJ) of the item COMMON in PATHS.
-- A thing to shoot at: whoever hits it sees for 15 seconds through it as through a camera (see hitcam).
-- No script and no level of the game uses it.
script("camobj", "OBJ", function(self, s)
    self:enable_sense_update()
    self:set_drag(1, 0, 1)
    self:set_body_size(300, 300, 300)
    self.script_int_a = 8 -- purpose unknown, nothing here reads the two
    self.script_int_b = 8
    self.health = 1000000 -- the field has 16 bits, so it becomes 16960
    self.pos_y = self.pos_y - 300 -- up
    self.collision_mask = 4 -- other actors
    self:replace_sense_flags(16) -- only turns
    self:on_event(at("hitcam"), event.hit)
end)
