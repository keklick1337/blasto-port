-- Script GOPLAT (OBJ) of the item COMMON in DYLAN.
-- A platform of SPORT3 that waits until the player steps on it and then goes round its marks for good. SWGPLAT goes on
-- here when its switch is on.
-- Bytes of the waypoints in the placement: 0 speed / 10, 1 wait at a mark in 10 ticks, 2 wait first until nobody stands
-- on it, 3 back to mark 0 after every move (so only marks 0 and 1 are used), 4 start at once.
script("GOPLAT", "OBJ", function(self, s)
    self.script_int_c = 0 -- time when the player was last on it
    self:on_event(part.on_touched_ground, event.touched_ground, 1)
    if self:get_waypoint_id(2) ~= 0 then
        self:on_event(part.on_too_far, event.too_far)
    end
    self.script_short_a = self:get_mark_count_of_model() -- number of marks
    self.script_short_b = 0 -- the mark it goes to
    if self:get_waypoint_id(4) == 0 then
        if self:get_waypoint_id(2) ~= 0 then
            repeat
                s:wait(10)
            until i32(game.game_time - self.script_int_c) > 3
        end
        -- The player is on it: touched within the last 3 ticks.
        repeat
            s:wait(10)
        until i32(game.game_time - self.script_int_c) <= 3
    end
    while true do
        -- script_int_a: speed, 50 if the placement gives none
        self.script_int_a = self:get_waypoint_id(0)
        if self.script_int_a ~= 0 then
            self.script_int_a = self.script_int_a * 10
        else
            self.script_int_a = 50
        end
        -- The move gives the number of ticks until it is there.
        self:start_loop_sound(game.get_ambient_sound_bank(), 18, 2112)
        s:wait(self:move_to_mark_of_model(self.script_short_b, self.script_int_a))
        self.vel_x = 0
        self.vel_y = 0
        self.vel_z = 0
        self:play_sound(game.get_ambient_sound_bank(), 22)
        self:stop_loop_sound(2112)
        if self:get_waypoint_id(1) ~= 0 then
            s:wait(self:get_waypoint_id(1) * 10)
        end
        self.script_short_b = self.script_short_b + 1
        if self.script_short_b >= self.script_short_a then
            self.script_short_b = 0
        end
        -- Straight back to mark 0, without a wait there.
        if self:get_waypoint_id(3) ~= 0 then
            self.script_short_b = 0
            self:start_loop_sound(game.get_ambient_sound_bank(), 18, 2112)
            s:wait(self:move_to_mark_of_model(self.script_short_b, self.script_int_a))
            self.vel_x = 0
            self.vel_y = 0
            self.vel_z = 0
            self:play_sound(game.get_ambient_sound_bank(), 22)
            self:stop_loop_sound(2112)
            self.script_short_b = self.script_short_b + 1
            if self.script_short_b >= self.script_short_a then
                self.script_short_b = 0
            end
        end
        s:wait(1)
    end
end)

-- The platform is about to be taken out of the level. Does nothing.
function part.on_too_far(self, s)
end

-- Something is on the platform, s[-1] says who. Notes the time for the player only.
function part.on_touched_ground(self, s)
    s:reserve(1)
    if game.player ~= s[-1] then
        return
    end
    self.script_int_c = game.game_time
end
