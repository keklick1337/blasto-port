-- Script BWPPLAT (OBJ) of the item COMMON in DYLAN.
-- A platform that swims along its marks like WPPLAT, but also bobs and turns, and is cut off at the surface: rocks
-- in DESERT1, and platforms in the FORT levels. Gargoyles that were shot down (GARGL) go on here.
script("BWPPLAT", "OBJ", function(self, s)
    self.draw_depth_offset = -32
    -- Only what is between these two heights is drawn: nothing below the height where it starts.
    self.clip_top_y = self.pos_y - 1000000
    self.clip_bottom_y = self.pos_y
    -- Byte 5 of the waypoints in the placement: not 0 = it does not bob and turn.
    if self:get_waypoint_id(5) == 0 then
        self:spawn(at("WPPLAT", "bob_and_turn"))
    end
    return s:jump(at("WPPLAT"))
end)
