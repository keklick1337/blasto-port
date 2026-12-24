-- Script TCONDIR (TAGGED) of the item COMMON in DYLAN.
-- Gives the direction of a stream of water or a conveyor belt. The marked polygon faces that way; the shared values
-- CONDIRX, Y, Z with its id keep it, and the game pushes who is on a floor with the same id.
script("TCONDIR", "TAGGED", function(self, s)
    local _
    -- vector_a: the direction, length 4096; vector_b: the middle of the polygon
    _, self.vector_a_x, self.vector_a_y, self.vector_a_z = self:get_part_polygon_normal(0, 0)
    _, self.vector_b_x, self.vector_b_y, self.vector_b_z = self:get_part_polygon_center(0, 0)
    self.script_int_a = 250000 -- only passed on by tell_level
    -- script_int_c is only a place for the old value, nobody reads it.
    local direction_exists
    direction_exists, self.script_int_c = self:get_surface_shared_value("CONDIRX", self.id)
    if direction_exists == 0 then
        self:create_surface_shared_value("CONDIRX", self.id, self.vector_a_x)
        self:create_surface_shared_value("CONDIRY", self.id, self.vector_a_y)
        self:create_surface_shared_value("CONDIRZ", self.id, self.vector_a_z)
    end
    self:on_event(at("TFLAREW", "on_message_received"), event.message_received, 1)
    self:spawn(part.tell_level)
    self.active = 0
end)

-- Tells the level every 5 ticks where the polygon is, as event 4. No script of the game waits for this event.
function part.tell_level(self, s)
    while true do
        local center_x = self.vector_b_x
        local center_y = self.vector_b_y
        local center_z = self.vector_b_z
        local range = self.script_int_a -- perhaps a distance squared (500 * 500)
        local stream_id = self.id
        local level = s:with(self.level)
        level:raise_event(4, center_x, center_y, center_z, range, stream_id)
        local _ = s:end_with()
        s:wait(5)
    end
end
