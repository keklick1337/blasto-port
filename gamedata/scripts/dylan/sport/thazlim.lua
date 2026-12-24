-- Script thazlim (TAGGED) of the item SPORT in DYLAN.
-- Writes the middles of the first two polygons of a surface in SPORT2 into the shared values HAZX0, HAZY0, HAZZ0 and
-- HAZX1, HAZY1, HAZZ1. By the name they are the limits of a hazard; no script of the game reads them.
-- vector_a, vector_b: the two places, script_int_c: how many were found, script_int_d: a value that was there before.
script("thazlim", "TAGGED", function(self, s)
    local found
    -- That part of TFLAREW only throws the messages away.
    self:on_event(at("TFLAREW", "on_message_received"), event.message_received, 1)
    -- The polygons are there only when their piece of the level is loaded: ask again until both are.
    while true do
        self.script_int_c = 0
        found, self.vector_a_x, self.vector_a_y, self.vector_a_z = self:get_part_polygon_center(0, 0)
        if found ~= 0 then
            self.script_int_c = self.script_int_c + 1
        end
        found, self.vector_b_x, self.vector_b_y, self.vector_b_z = self:get_part_polygon_center(0, 1)
        if found ~= 0 then
            self.script_int_c = self.script_int_c + 1
        end
        if self.script_int_c == 2 then
            break
        end
        s:wait(5)
    end
    -- The six values are made where they do not exist yet, then set.
    found, self.script_int_d = self:get_surface_shared_value("HAZX0", self.id)
    if found == 0 then
        self:create_surface_shared_value("HAZX0", self.id, self.script_int_d)
    end
    found, self.script_int_d = self:get_surface_shared_value("HAZY0", self.id)
    if found == 0 then
        self:create_surface_shared_value("HAZY0", self.id, self.script_int_d)
    end
    found, self.script_int_d = self:get_surface_shared_value("HAZZ0", self.id)
    if found == 0 then
        self:create_surface_shared_value("HAZZ0", self.id, self.script_int_d)
    end
    found, self.script_int_d = self:get_surface_shared_value("HAZX1", self.id)
    if found == 0 then
        self:create_surface_shared_value("HAZX1", self.id, self.script_int_d)
    end
    found, self.script_int_d = self:get_surface_shared_value("HAZY1", self.id)
    if found == 0 then
        self:create_surface_shared_value("HAZY1", self.id, self.script_int_d)
    end
    found, self.script_int_d = self:get_surface_shared_value("HAZZ1", self.id)
    if found == 0 then
        self:create_surface_shared_value("HAZZ1", self.id, self.script_int_d)
    end
    self:set_surface_shared_value("HAZX0", self.id, self.vector_a_x)
    self:set_surface_shared_value("HAZY0", self.id, self.vector_a_y)
    self:set_surface_shared_value("HAZZ0", self.id, self.vector_a_z)
    self:set_surface_shared_value("HAZX1", self.id, self.vector_b_x)
    self:set_surface_shared_value("HAZY1", self.id, self.vector_b_y)
    self:set_surface_shared_value("HAZZ1", self.id, self.vector_b_z)
end)
