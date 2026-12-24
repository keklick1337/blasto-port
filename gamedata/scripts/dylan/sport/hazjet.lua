-- Script hazjet (OBJ) of the item SPORT in DYLAN.
-- The moving machine MOVJET1 of SPORT2: it goes from mark to mark of its model, round and round, with a short stop at
-- each. The name says a jet of flames; this script only moves it.
-- script_short_a: the mark, script_int_a: the speed. Waypoint 0 of the placement is no place here but the speed
-- divided by 10; without one it is 60.
script("hazjet", "OBJ", function(self, s)
    self.script_short_a = 0
    while true do
        self.script_int_a = self:get_waypoint_id(0)
        if self.script_int_a ~= 0 then
            self.script_int_a = self.script_int_a * 10
        else
            self.script_int_a = 60
        end
        -- The command sets the velocity and gives the frames of the way.
        s:wait(self:move_to_mark_of_model(self.script_short_a, self.script_int_a))
        self.vel_x = 0
        self.vel_y = 0
        self.vel_z = 0
        s:wait(10)
        self.script_short_a = self.script_short_a + 1
        local next_mark = self.script_short_a
        if self:get_mark_count_of_model() <= next_mark then
            self.script_short_a = 0
        end
    end
end)
