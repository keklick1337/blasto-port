-- Script STMINIT (OBJ) of the item DESERT1 in MATT.
-- Prepares a rock over a vent of steam: its clouds of steam and the heights between which STMUP and STMDOWN move it.
-- Mark 0 of the model is its lowest point, mark 1 the highest, mark 2 the vent.
-- billboards: in the lowest byte the cloud below the rock, in the next the one at the vent.
-- script_int_a: lowest height, script_int_b: highest height, vector_a: the vent.
-- script_short_b and script_short_c get the z of the marks, which nobody uses: script_short_b is overwritten.
script("STMINIT", "OBJ", function(self, s)
    local _
    self.collision_kind = 1024 -- 0x400: a solid thing
    self:load_effect_textures(6)
    self.billboards = self:create_billboard(21, 0, sar(self.height, 1), 0, 1) -- 21: a cloud of steam, moves with it
    game.set_billboard_size(self.billboards, 100)
    game.set_billboard_depth_bias(self.billboards, 0)
    game.set_billboard_hidden(1, self.billboards)
    _, _, self.script_int_a, self.script_short_b = self:get_mark_of_model(0)
    _, _, self.script_int_b, self.script_short_c = self:get_mark_of_model(1)
    _, self.vector_a_x, self.vector_a_y, self.vector_a_z = self:get_mark_of_model(2)
    local vent_cloud = i32(self:create_billboard(21, self.vector_a_x, self.vector_a_y - 100, self.vector_a_z, 0) << 8)
    self.billboards = self.billboards | vent_cloud
    game.set_billboard_size(sar(self.billboards, 8) & 255, 20)
    -- The vent is more than 500 below the rock even at its lowest point: it always floats on a column of steam.
    if i32(self.vector_a_y - self.script_int_a - sar(self.height, 1)) > 500 then
        self.script_short_d = 1
    end
end)
