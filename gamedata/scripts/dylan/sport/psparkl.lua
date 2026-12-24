-- Script psparkl (TAGGED) of the item SPORT in DYLAN.
-- Four small grey flares in the middle of the first four polygons of a surface.
-- vector_a to vector_d: the four places, billboards: the four flares, one handle per byte.
script("psparkl", "TAGGED", function(self, s)
    local found
    -- That part of TFLAREW only throws the messages away.
    self:on_event(at("TFLAREW", "on_message_received"), event.message_received, 1)
    -- The polygons are there only when their piece of the level is loaded: ask again until all four are.
    while true do
        s:wait(5)
        found, self.vector_a_x, self.vector_a_y, self.vector_a_z = self:get_part_polygon_center(0, 0)
        if found ~= 0 then
            found, self.vector_b_x, self.vector_b_y, self.vector_b_z = self:get_part_polygon_center(0, 1)
            if found ~= 0 then
                found, self.vector_c_x, self.vector_c_y, self.vector_c_z = self:get_part_polygon_center(0, 2)
                if found ~= 0 then
                    found, self.vector_d_x, self.vector_d_y, self.vector_d_z = self:get_part_polygon_center(0, 3)
                    if found ~= 0 then
                        break
                    end
                end
            end
        end
    end
    -- Billboard type 4 is a flare.
    self.billboards = self:create_billboard(4, self.vector_a_x, self.vector_a_y, self.vector_a_z, 0)
    local second_flare = i32(self:create_billboard(4, self.vector_b_x, self.vector_b_y, self.vector_b_z, 0) << 8)
    self.billboards = self.billboards | second_flare
    local third_flare = i32(self:create_billboard(4, self.vector_c_x, self.vector_c_y, self.vector_c_z, 0) << 16)
    self.billboards = self.billboards | third_flare
    local fourth_flare = i32(self:create_billboard(4, self.vector_d_x, self.vector_d_y, self.vector_d_z, 0) << 24)
    self.billboards = self.billboards | fourth_flare
    game.set_billboard_size(self.billboards & 255, 5)
    game.set_billboard_size(sar(self.billboards, 8) & 255, 5)
    game.set_billboard_size(sar(self.billboards, 16) & 255, 5)
    game.set_billboard_size(sar(self.billboards, 24) & 255, 5)
    game.set_billboard_color(self.billboards & 255, 120, 120, 120)
    game.set_billboard_color(sar(self.billboards, 8) & 255, 120, 120, 120)
    game.set_billboard_color(sar(self.billboards, 16) & 255, 120, 120, 120)
    game.set_billboard_color(sar(self.billboards, 24) & 255, 120, 120, 120)
end)
