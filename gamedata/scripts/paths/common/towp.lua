-- Script towp (OBJ) of the item COMMON in PATHS.
-- A subroutine (SPIDERM): moves the actor in a straight line to one of its waypoints, through everything in its way.
-- Arguments: s[-2] = number of the waypoint in its path, s[-1] = ticks. Result: 1.
script("towp", "OBJ", function(self, s)
    s:reserve(2)
    local waypoint_x = self:get_waypoint_x(s[-2])
    local waypoint_y = self:get_waypoint_y(s[-2])
    local waypoint_z = self:get_waypoint_z(s[-2])
    s:push(waypoint_x, waypoint_y, waypoint_z, s[-1])
    s:call(at("topos"), 4)
    -- Always 1.
    local arrived = s.result
    return s:ret(arrived)
end)
