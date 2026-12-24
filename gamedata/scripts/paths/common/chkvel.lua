-- Script chkvel (OBJ) of the item COMMON in PATHS.
-- A tool of the developers: prints in every tick two squares of distances, the one below which DoIdle takes a way
-- point as reached and the one to the present way point (script_short_b). The release prints nothing, and no script
-- starts it.
script("chkvel", "OBJ", function(self, s)
    while true do
        game.debug_print_value("speed", game.get_far_distance())
        game.debug_print_value("tt ", self:distance_squared_to_waypoint(self.script_short_b))
        s:wait(1)
    end
end)
