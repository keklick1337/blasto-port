-- Script WPPLAT (OBJ) of the item COMMON in DYLAN.
-- A platform that goes round its marks all the time. BWPPLAT, CRPLAT and SWPPLAT go on here.
-- Bytes of the waypoints in the placement: 0 speed / 10, 1 wait at a mark in ticks + 1, 2 to 5 see bob_and_turn and
-- BWPPLAT, 7 a pear walks on it (addpear).
script("WPPLAT", "OBJ", function(self, s)
    self.script_short_a = self:get_mark_count_of_model() -- number of marks
    self.script_short_b = 0 -- the mark it goes to
    self:enable_sense_update()
    -- For bob_and_turn: phase and middle height.
    self.script_short_d = 10
    self.script_int_d = self.pos_y
    self:spawn("addpear")
    while true do
        -- script_int_a: speed, 50 if the placement gives none
        self.script_int_a = self:get_waypoint_id(0)
        if self.script_int_a ~= 0 then
            self.script_int_a = self.script_int_a * 10
        else
            self.script_int_a = 50
        end
        -- script_int_b: ticks it waits at a mark, 10 if the placement gives none
        self.script_int_b = self:get_waypoint_id(1)
        if self.script_int_b ~= 0 then
            self.script_int_b = self.script_int_b - 1
        else
            self.script_int_b = 10
        end
        -- The move gives the number of ticks until it is there.
        self:start_loop_sound(game.get_ambient_sound_bank(), 18, 2112)
        s:wait(self:move_to_mark_of_model(self.script_short_b, self.script_int_a))
        self.vel_x = 0
        self.vel_y = 0
        self.vel_z = 0
        self:play_sound(game.get_ambient_sound_bank(), 22)
        self:stop_loop_sound(2112)
        s:wait(self.script_int_b)
        self.script_short_b = self.script_short_b + 1
        if self.script_short_b >= self.script_short_a then
            self.script_short_b = 0
        end
    end
end)

-- Bobs up and down and turns, beside the movement. Started by BWPPLAT.
function part.bob_and_turn(self, s)
    s:reserve(3)
    -- s[-3]: how fast it bobs, a step of the phase (4096 = once up and down); byte 4, or 48.
    s[-3] = self:get_waypoint_id(4)
    if s[-3] == 0 then
        s[-3] = 48
    end
    -- s[-2]: how far it bobs, a shift: one more is half as far; byte 2, or 6 (96 up and 32 down).
    s[-2] = self:get_waypoint_id(2)
    if s[-2] == 0 then
        s[-2] = 6
    end
    -- s[-1]: how fast it turns, an angle for each tick (4096 = a full turn); byte 3, or 4. 100 = not at all.
    s[-1] = self:get_waypoint_id(3)
    if s[-1] == 0 then
        s[-1] = 4
    end
    if s[-1] == 100 then
        s[-1] = 0
    end
    while true do
        self.rot_y = self.rot_y + s[-1]
        local middle_height = self.script_int_d
        local wave = i32(game.sine(self.script_short_d) - 2048)
        self.pos_y = middle_height + sar(wave, s[-2])
        self.script_short_d = self.script_short_d + s[-3]
        s:wait(1)
    end
end
